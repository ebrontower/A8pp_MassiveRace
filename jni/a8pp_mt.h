#pragma once
// Lightweight, zero-allocation ARM64 multi-core futex worker pool for A8++ MassiveRace.
// - Spawns 3 persistent background workers (+ calling main thread = 4 concurrent threads).
// - Automatically detects the main thread's CPU core (e.g. CPU7) and binds workers to all
//   OTHER online cores (e.g. CPU0..6, including idle 2nd Prime core CPU6), ensuring workers
//   NEVER preempt the main game/OpenGL thread.
// - Uses private Linux futexes with a tiny yield window for back-to-back frame stages, then
//   sleeps completely idle with zero CPU/battery burn in menus or pauses.
// - Strictly -fno-exceptions -fno-rtti -nostdlib++ safe (zero libc++_shared dependency).

#include <android/log.h>
#include <linux/futex.h>
#include <pthread.h>
#include <sched.h>
#include <stdint.h>
#include <string.h>
#include <sys/prctl.h>
#include <sys/resource.h>
#include <sys/syscall.h>
#include <unistd.h>

#define MT_LOGI(...) __android_log_print(ANDROID_LOG_INFO, "A8PP_MT", __VA_ARGS__)
#define MT_LOGW(...) __android_log_print(ANDROID_LOG_WARN, "A8PP_MT", __VA_ARGS__)

namespace a8mt {

static constexpr int MAX_WORKERS = 3;
static constexpr int MAX_THREADS = MAX_WORKERS + 1; // 0 = main thread, 1..3 = workers

using TaskFn = void(*)(int thread_idx, int begin, int end, void* ctx);

static thread_local bool g_in_worker = false;

static inline void futex_wait(uint32_t* addr, uint32_t expected) {
    syscall(SYS_futex, addr, FUTEX_WAIT_PRIVATE, expected, nullptr, nullptr, 0);
}

static inline void futex_wake(uint32_t* addr, int count) {
    syscall(SYS_futex, addr, FUTEX_WAKE_PRIVATE, count, nullptr, nullptr, 0);
}

struct Pool {
    alignas(64) uint32_t gen     = 0;
    alignas(64) uint32_t pending = 0;
    alignas(64) uint32_t booted  = 0;

    TaskFn   job_fn  = nullptr;
    void*    job_ctx = nullptr;
    int      chunk_beg[MAX_THREADS]{};
    int      chunk_end[MAX_THREADS]{};

    pthread_t threads[MAX_WORKERS]{};
    int       worker_ids[MAX_WORKERS]{};
    int       main_cpu_avoid = -1;
    int       num_cpus       = 1;
    uint32_t  init_state     = 0; // 0=uninit, 1=starting, 2=ready, 3=disabled
    uint64_t  dispatches     = 0;
    uint64_t  worker_items   = 0;

    static void apply_worker_affinity(int avoid_cpu, int ncpu) {
        if (ncpu <= 1) return;
        cpu_set_t mask;
        CPU_ZERO(&mask);
        int added = 0;
        for (int c = 0; c < ncpu && c < CPU_SETSIZE; ++c) {
            if (c == avoid_cpu) continue;
            CPU_SET(c, &mask);
            ++added;
        }
        if (added > 0) {
            sched_setaffinity(0, sizeof(mask), &mask);
        }
    }

    static void* worker_entry(void* arg);

    bool ensure_ready() {
        uint32_t st = __atomic_load_n(&init_state, __ATOMIC_ACQUIRE);
        if (st == 2u) return true;
        if (st == 3u) return false;
        uint32_t exp = 0u;
        if (!__atomic_compare_exchange_n(&init_state, &exp, 1u, false, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE)) {
            return __atomic_load_n(&init_state, __ATOMIC_ACQUIRE) == 2u;
        }

        long n = sysconf(_SC_NPROCESSORS_CONF);
        num_cpus = (n > 1 && n <= 64) ? (int)n : 1;
        if (num_cpus < 2) {
            __atomic_store_n(&init_state, 3u, __ATOMIC_RELEASE);
            return false;
        }

        // Detect main thread's core so workers stay off it (e.g. avoid CPU7 on 8 Elite).
        int cur = sched_getcpu();
        main_cpu_avoid = (cur >= 0 && cur < num_cpus) ? cur : (num_cpus - 1);

        int created = 0;
        for (int w = 0; w < MAX_WORKERS; ++w) {
            worker_ids[w] = w + 1; // thread_idx 1..MAX_WORKERS
            if (pthread_create(&threads[w], nullptr, worker_entry, &worker_ids[w]) == 0) {
                pthread_detach(threads[w]);
                ++created;
            }
        }
        if (created != MAX_WORKERS) {
            MT_LOGW("WorkerPool partial create (%d/%d), disabling MT", created, MAX_WORKERS);
            __atomic_store_n(&init_state, 3u, __ATOMIC_RELEASE);
            return false;
        }

        for (int i = 0; i < 200; ++i) {
            if (__atomic_load_n(&booted, __ATOMIC_ACQUIRE) >= (uint32_t)MAX_WORKERS) break;
            usleep(100);
        }
        __atomic_store_n(&init_state, 2u, __ATOMIC_RELEASE);
        MT_LOGI("WorkerPool ready: %d workers (+main=%d threads), cpus=%d, workers avoid main CPU%d",
                MAX_WORKERS, MAX_THREADS, num_cpus, main_cpu_avoid);
        return true;
    }

    void parallel_for(int count, int min_chunk, TaskFn fn, void* ctx) {
        if (count <= 0 || !fn) return;
        if (g_in_worker || count < min_chunk * 2 || !ensure_ready()) {
            fn(0, 0, count, ctx);
            return;
        }

        int step = (count + MAX_THREADS - 1) / MAX_THREADS;
        if (step < min_chunk) step = min_chunk;
        int cur = 0;
        int w_items = 0;
        for (int t = 0; t < MAX_THREADS; ++t) {
            int nxt = cur + step;
            if (nxt > count) nxt = count;
            chunk_beg[t] = cur;
            chunk_end[t] = nxt;
            if (t > 0) w_items += (nxt - cur);
            cur = nxt;
        }
        if (cur < count) {
            chunk_end[MAX_THREADS - 1] = count;
            w_items += (count - cur);
        }

        job_fn  = fn;
        job_ctx = ctx;
        __atomic_store_n(&pending, (uint32_t)MAX_WORKERS, __ATOMIC_RELAXED);
        uint32_t next_gen = __atomic_load_n(&gen, __ATOMIC_RELAXED) + 1u;
        __atomic_store_n(&gen, next_gen, __ATOMIC_RELEASE);
        futex_wake(&gen, MAX_WORKERS);

        if (chunk_beg[0] < chunk_end[0]) {
            fn(0, chunk_beg[0], chunk_end[0], ctx);
        }

        while (true) {
            uint32_t p = __atomic_load_n(&pending, __ATOMIC_ACQUIRE);
            if (p == 0u) break;
            bool done = false;
            for (int sp = 0; sp < 160; ++sp) {
                if (__atomic_load_n(&pending, __ATOMIC_ACQUIRE) == 0u) {
                    done = true;
                    break;
                }
                asm volatile("yield" ::: "memory");
            }
            if (done) break;
            p = __atomic_load_n(&pending, __ATOMIC_ACQUIRE);
            if (p == 0u) break;
            futex_wait(&pending, p);
        }

        ++dispatches;
        worker_items += (uint64_t)w_items;
    }
};

static Pool g_pool;

inline void* Pool::worker_entry(void* arg) {
    g_in_worker = true;
    int slot = *(int*)arg; // 1..MAX_WORKERS
    char tname[16];
    tname[0] = 'A'; tname[1] = '8'; tname[2] = 'M'; tname[3] = 'T';
    tname[4] = '_'; tname[5] = (char)('0' + slot); tname[6] = '\0';
    prctl(PR_SET_NAME, (unsigned long)tname, 0, 0, 0);
    setpriority(PRIO_PROCESS, 0, -8);
    apply_worker_affinity(g_pool.main_cpu_avoid, g_pool.num_cpus);

    __atomic_add_fetch(&g_pool.booted, 1u, __ATOMIC_RELEASE);

    uint32_t my_gen = 0;
    while (true) {
        uint32_t g = __atomic_load_n(&g_pool.gen, __ATOMIC_ACQUIRE);
        if (g == my_gen) {
            for (int sp = 0; sp < 320; ++sp) {
                g = __atomic_load_n(&g_pool.gen, __ATOMIC_ACQUIRE);
                if (g != my_gen) break;
                asm volatile("yield" ::: "memory");
            }
            if (g == my_gen) {
                futex_wait(&g_pool.gen, my_gen);
                continue;
            }
        }
        my_gen = g;
        int beg = g_pool.chunk_beg[slot];
        int end = g_pool.chunk_end[slot];
        if (beg < end) {
            g_pool.job_fn(slot, beg, end, g_pool.job_ctx);
        }
        if (__atomic_sub_fetch(&g_pool.pending, 1u, __ATOMIC_ACQ_REL) == 0u) {
            futex_wake(&g_pool.pending, 1);
        }
    }
    return nullptr;
}

template <typename Fn>
static inline void parallel_for(int count, int min_chunk, const Fn& fn) {
    struct Wrap {
        const Fn* fn;
        static void call(int tid, int b, int e, void* c) {
            (*((const Wrap*)c)->fn)(tid, b, e);
        }
    } w{ &fn };
    g_pool.parallel_for(count, min_chunk, Wrap::call, &w);
}

// ============================================================================
// Fast Inlined Introsort + 4-Way Parallel Merge Sort for RenderItem* queues
// ============================================================================
template <typename Less>
static inline void insertion_sort_ptrs(void** a, int n, Less less) {
    for (int i = 1; i < n; ++i) {
        void* key = a[i];
        int j = i - 1;
        while (j >= 0 && less(key, a[j])) {
            a[j + 1] = a[j];
            --j;
        }
        a[j + 1] = key;
    }
}

template <typename Less>
static inline void sift_down_ptrs(void** a, int start, int n, Less less) {
    int root = start;
    while (true) {
        int child = root * 2 + 1;
        if (child >= n) break;
        if (child + 1 < n && less(a[child], a[child + 1])) ++child;
        if (less(a[root], a[child])) {
            void* tmp = a[root]; a[root] = a[child]; a[child] = tmp;
            root = child;
        } else {
            break;
        }
    }
}

template <typename Less>
static inline void heapsort_ptrs(void** a, int n, Less less) {
    for (int i = n / 2 - 1; i >= 0; --i) sift_down_ptrs(a, i, n, less);
    for (int i = n - 1; i > 0; --i) {
        void* tmp = a[0]; a[0] = a[i]; a[i] = tmp;
        sift_down_ptrs(a, 0, i, less);
    }
}

template <typename Less>
static void introsort_ptrs(void** a, int n, int depth, Less less) {
    while (n > 20) {
        if (depth == 0) {
            heapsort_ptrs(a, n, less);
            return;
        }
        --depth;
        int mid = n >> 1;
        if (less(a[mid], a[0]))     { void* t = a[mid]; a[mid] = a[0];     a[0] = t; }
        if (less(a[n - 1], a[0]))   { void* t = a[n - 1]; a[n - 1] = a[0]; a[0] = t; }
        if (less(a[n - 1], a[mid])) { void* t = a[n - 1]; a[n - 1] = a[mid]; a[mid] = t; }
        void* pivot = a[mid];
        int i = 0, j = n - 1;
        while (true) {
            while (less(a[i], pivot)) ++i;
            while (less(pivot, a[j])) --j;
            if (i >= j) break;
            void* t = a[i]; a[i] = a[j]; a[j] = t;
            ++i; --j;
        }
        int left_n = j + 1;
        if (left_n <= 0) left_n = 1;
        else if (left_n >= n) left_n = n - 1;
        int right_n = n - left_n;
        if (left_n < right_n) {
            introsort_ptrs(a, left_n, depth, less);
            a += left_n;
            n = right_n;
        } else {
            introsort_ptrs(a + left_n, right_n, depth, less);
            n = left_n;
        }
    }
    insertion_sort_ptrs(a, n, less);
}

template <typename Less>
static inline void merge_runs(void** dst, void** a, int na, void** b, int nb, Less less) {
    int i = 0, j = 0, k = 0;
    while (i < na && j < nb) {
        if (less(b[j], a[i])) dst[k++] = b[j++];
        else                  dst[k++] = a[i++];
    }
    if (i < na) memcpy(dst + k, a + i, (size_t)(na - i) * sizeof(void*));
    else if (j < nb) memcpy(dst + k, b + j, (size_t)(nb - j) * sizeof(void*));
}

template <typename Less>
static inline void parallel_sort_ptrs(void** arr, int n, void** scratch, bool use_mt, Less less) {
    if (n <= 1) return;
    int max_depth = 24;
    if (!use_mt || n < 384 || !scratch || g_in_worker) {
        introsort_ptrs(arr, n, max_depth, less);
        return;
    }
    const int c0 = 0;
    const int c1 = n >> 2;
    const int c2 = n >> 1;
    const int c3 = (n * 3) >> 2;
    const int c4 = n;
    const int cuts[5] = { c0, c1, c2, c3, c4 };

    parallel_for(4, 1, [&](int, int b, int e) {
        for (int q = b; q < e; ++q) {
            int len = cuts[q + 1] - cuts[q];
            if (len > 1) introsort_ptrs(arr + cuts[q], len, max_depth, less);
        }
    });

    parallel_for(2, 1, [&](int, int b, int e) {
        for (int h = b; h < e; ++h) {
            if (h == 0) {
                merge_runs(scratch + c0, arr + c0, c1 - c0, arr + c1, c2 - c1, less);
            } else {
                merge_runs(scratch + c2, arr + c2, c3 - c2, arr + c3, c4 - c3, less);
            }
        }
    });

    merge_runs(arr, scratch + c0, c2 - c0, scratch + c2, c4 - c2, less);
}

} // namespace a8mt
