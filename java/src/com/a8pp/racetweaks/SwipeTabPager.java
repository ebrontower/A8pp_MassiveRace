package com.a8pp.racetweaks;

import android.content.Context;
import android.view.MotionEvent;
import android.view.VelocityTracker;
import android.view.View;
import android.view.ViewConfiguration;
import android.view.ViewGroup;
import android.widget.HorizontalScrollView;
import android.widget.OverScroller;
import android.widget.SeekBar;

/**
 * Lightweight zero-dependency horizontal swipe pager compatible with d8 --no-desugaring.
 * Protects SeekBar sliders and overflowing HorizontalScrollViews from accidental page swipes,
 * and locks out horizontal drag once vertical scrolling wins a gesture.
 */
public final class SwipeTabPager extends ViewGroup {

    public interface PageChangeListener {
        void onPageSelected(int index);
    }

    private final OverScroller mScroller;
    private final int mTouchSlop;
    private final int mMinFlingVel;
    private final int mSeekMarginPx;
    private final int[] mLocBuf = new int[2];

    private VelocityTracker mVelocityTracker;
    private PageChangeListener mListener;
    private int mCurrentPage = 0;
    private boolean mDragging = false;
    private boolean mBlockIntercept = false;
    private float mDownX = 0f;
    private float mDownY = 0f;
    private float mLastX = 0f;

    public SwipeTabPager(Context context) {
        super(context);
        mScroller = new OverScroller(context);
        ViewConfiguration vc = ViewConfiguration.get(context);
        mTouchSlop = vc.getScaledTouchSlop();
        mMinFlingVel = Math.max(450, vc.getScaledMinimumFlingVelocity());
        float density = context.getResources().getDisplayMetrics().density;
        mSeekMarginPx = Math.round(10f * density);
    }

    public void setPageChangeListener(PageChangeListener listener) {
        mListener = listener;
    }

    public int getCurrentPage() {
        return mCurrentPage;
    }

    public void setCurrentPage(int index, boolean smooth) {
        int count = getChildCount();
        if (count <= 0) {
            mCurrentPage = 0;
            return;
        }
        int clamped = index;
        if (clamped < 0) clamped = 0;
        if (clamped >= count) clamped = count - 1;
        boolean changed = (clamped != mCurrentPage);
        mCurrentPage = clamped;

        int w = getWidth();
        if (w > 0) {
            int dstX = clamped * w;
            int curX = getScrollX();
            if (!mScroller.isFinished()) {
                mScroller.abortAnimation();
            }
            if (smooth && curX != dstX) {
                int dx = dstX - curX;
                int dur = Math.min(300, Math.max(180, Math.abs(dx) * 260 / Math.max(1, w)));
                mScroller.startScroll(curX, 0, dx, 0, dur);
                postInvalidateOnAnimation();
            } else {
                scrollTo(dstX, 0);
            }
        }
        if (changed && mListener != null) {
            mListener.onPageSelected(clamped);
        }
    }

    @Override
    protected void onMeasure(int widthMeasureSpec, int heightMeasureSpec) {
        int w = MeasureSpec.getSize(widthMeasureSpec);
        int h = MeasureSpec.getSize(heightMeasureSpec);
        int childWSpec = MeasureSpec.makeMeasureSpec(w, MeasureSpec.EXACTLY);
        int childHSpec = MeasureSpec.makeMeasureSpec(h, MeasureSpec.EXACTLY);
        int count = getChildCount();
        for (int i = 0; i < count; ++i) {
            View child = getChildAt(i);
            if (child.getVisibility() != GONE) {
                child.measure(childWSpec, childHSpec);
            }
        }
        setMeasuredDimension(w, h);
    }

    @Override
    protected void onLayout(boolean changed, int l, int t, int r, int b) {
        int w = r - l;
        int h = b - t;
        int count = getChildCount();
        for (int i = 0; i < count; ++i) {
            View child = getChildAt(i);
            child.layout(i * w, 0, (i + 1) * w, h);
        }
        if (mCurrentPage >= count && count > 0) {
            mCurrentPage = count - 1;
        }
        if (!mDragging && mScroller.isFinished() && w > 0) {
            int targetX = mCurrentPage * w;
            if (getScrollX() != targetX) {
                scrollTo(targetX, 0);
            }
        }
    }

    private boolean isPointInHorizontalControl(View v, float rawX, float rawY) {
        if (v == null || v.getVisibility() != VISIBLE) return false;
        v.getLocationOnScreen(mLocBuf);
        int left = mLocBuf[0];
        int top = mLocBuf[1];
        int right = left + v.getWidth();
        int bottom = top + v.getHeight();
        int vPad = (v instanceof SeekBar) ? mSeekMarginPx : 0;
        if (rawX < left || rawX > right || rawY < (top - vPad) || rawY > (bottom + vPad)) {
            return false;
        }
        if (v instanceof SeekBar) {
            return true;
        }
        if (v instanceof HorizontalScrollView) {
            if (v.canScrollHorizontally(-1) || v.canScrollHorizontally(1)) {
                return true;
            }
        }
        if (v instanceof ViewGroup) {
            ViewGroup vg = (ViewGroup) v;
            for (int i = vg.getChildCount() - 1; i >= 0; --i) {
                if (isPointInHorizontalControl(vg.getChildAt(i), rawX, rawY)) {
                    return true;
                }
            }
        }
        return false;
    }

    private void recycleVelocityTracker() {
        if (mVelocityTracker != null) {
            mVelocityTracker.recycle();
            mVelocityTracker = null;
        }
    }

    @Override
    public boolean onInterceptTouchEvent(MotionEvent ev) {
        if (getChildCount() <= 1) return false;
        int action = ev.getActionMasked();
        if (action == MotionEvent.ACTION_DOWN) {
            mDownX = ev.getX();
            mDownY = ev.getY();
            mLastX = mDownX;
            mDragging = false;
            View cur = (mCurrentPage >= 0 && mCurrentPage < getChildCount()) ? getChildAt(mCurrentPage) : null;
            mBlockIntercept = isPointInHorizontalControl(cur, ev.getRawX(), ev.getRawY());
            recycleVelocityTracker();
            return false;
        } else if (action == MotionEvent.ACTION_MOVE) {
            if (mBlockIntercept) return false;
            float dx = ev.getX() - mDownX;
            float dy = ev.getY() - mDownY;
            float adx = Math.abs(dx);
            float ady = Math.abs(dy);
            if (ady > mTouchSlop && ady > adx) {
                mBlockIntercept = true;
                return false;
            }
            if (adx > mTouchSlop && adx > ady * 1.3f) {
                mDragging = true;
                mLastX = ev.getX();
                if (!mScroller.isFinished()) {
                    mScroller.abortAnimation();
                }
                mVelocityTracker = VelocityTracker.obtain();
                mVelocityTracker.addMovement(ev);
                if (getParent() != null) {
                    getParent().requestDisallowInterceptTouchEvent(true);
                }
                return true;
            }
        } else if (action == MotionEvent.ACTION_UP || action == MotionEvent.ACTION_CANCEL) {
            mDragging = false;
            mBlockIntercept = false;
            recycleVelocityTracker();
        }
        return mDragging;
    }

    @Override
    public boolean onTouchEvent(MotionEvent ev) {
        int count = getChildCount();
        int w = getWidth();
        if (count <= 1 || w <= 0) return false;

        if (mVelocityTracker == null) {
            mVelocityTracker = VelocityTracker.obtain();
        }
        mVelocityTracker.addMovement(ev);

        int action = ev.getActionMasked();
        if (action == MotionEvent.ACTION_DOWN) {
            if (!mScroller.isFinished()) mScroller.abortAnimation();
            mLastX = ev.getX();
            mDownX = mLastX;
            return true;
        } else if (action == MotionEvent.ACTION_MOVE) {
            float x = ev.getX();
            float deltaX = mLastX - x;
            mLastX = x;
            int curX = getScrollX();
            int maxX = (count - 1) * w;
            if ((curX <= 0 && deltaX < 0f) || (curX >= maxX && deltaX > 0f)) {
                deltaX *= 0.28f;
            }
            int nextX = curX + Math.round(deltaX);
            int pad = w / 5;
            if (nextX < -pad) nextX = -pad;
            if (nextX > maxX + pad) nextX = maxX + pad;
            scrollTo(nextX, 0);
            return true;
        } else if (action == MotionEvent.ACTION_UP || action == MotionEvent.ACTION_CANCEL) {
            mDragging = false;
            mBlockIntercept = false;
            mVelocityTracker.computeCurrentVelocity(1000);
            float vx = mVelocityTracker.getXVelocity();
            recycleVelocityTracker();

            int target = mCurrentPage;
            int curX = getScrollX();
            int pageStartX = mCurrentPage * w;
            int offset = curX - pageStartX;

            if (vx < -mMinFlingVel && offset > 0) {
                target = mCurrentPage + 1;
            } else if (vx > mMinFlingVel && offset < 0) {
                target = mCurrentPage - 1;
            } else if (offset > w * 0.25f) {
                target = mCurrentPage + 1;
            } else if (offset < -w * 0.25f) {
                target = mCurrentPage - 1;
            }
            if (target < 0) target = 0;
            if (target >= count) target = count - 1;
            setCurrentPage(target, true);
            return true;
        }
        return true;
    }

    @Override
    public void computeScroll() {
        if (mScroller.computeScrollOffset()) {
            scrollTo(mScroller.getCurrX(), 0);
            postInvalidateOnAnimation();
        }
    }
}
