package dev.shandalar;

import android.view.MotionEvent;
import android.view.View;
import android.view.ViewConfiguration;

/**
 * Two fingers zoom and move a view that fills its window. Android applies the same transform to
 * the touches it gives the view, so the game needs to know nothing about it.
 */
final class PinchZoom {
    private static final float MAX_SCALE = 4f;
    /** Letting go just above full size goes back to it. */
    private static final float SNAP_SCALE = 1.05f;

    private final View view;
    private final float slop;
    private float scale = 1f;
    private float left;
    private float top;
    /** From the second finger's touch until the last finger is lifted. */
    private boolean active;
    private boolean zooming;
    private float startSpan;
    private float lastSpan;
    private float lastX;
    private float lastY;

    PinchZoom(View view) {
        this.view = view;
        slop = ViewConfiguration.get(view.getContext()).getScaledTouchSlop();
        view.setPivotX(0);
        view.setPivotY(0);
        view.addOnLayoutChangeListener((v, l, t, r, b, oldL, oldT, oldR, oldB) -> apply());
    }

    /** Whether the event, in window coordinates, is part of a two-finger gesture. */
    boolean onTouch(MotionEvent event) {
        switch (event.getActionMasked()) {
            case MotionEvent.ACTION_DOWN:
                active = false;
                return false;
            case MotionEvent.ACTION_POINTER_DOWN:
                active = true;
                begin(event, -1);
                return true;
            case MotionEvent.ACTION_POINTER_UP:
                if (active) {
                    begin(event, event.getActionIndex());
                }
                return active;
            case MotionEvent.ACTION_MOVE:
                if (active && event.getPointerCount() >= 2) {
                    move(event);
                }
                return active;
            case MotionEvent.ACTION_UP:
            case MotionEvent.ACTION_CANCEL:
                if (active && scale < SNAP_SCALE) {
                    scale = 1f;
                    apply();
                }
                boolean was = active;
                active = false;
                return was;
            default:
                return active;
        }
    }

    /** Measure from here on, without the finger that is being lifted. */
    private void begin(MotionEvent event, int lifted) {
        zooming = false;
        int first = lifted == 0 ? 1 : 0;
        int second = lifted == first + 1 ? first + 2 : first + 1;
        if (second < event.getPointerCount()) {
            measure(event, first, second);
            startSpan = lastSpan;
        }
    }

    private void measure(MotionEvent event, int first, int second) {
        lastX = (event.getX(first) + event.getX(second)) / 2;
        lastY = (event.getY(first) + event.getY(second)) / 2;
        lastSpan = (float) Math.hypot(event.getX(first) - event.getX(second),
            event.getY(first) - event.getY(second));
    }

    private void move(MotionEvent event) {
        float oldX = lastX;
        float oldY = lastY;
        float oldSpan = lastSpan;
        measure(event, 0, 1);
        if (!zooming && Math.abs(lastSpan - startSpan) > slop) {
            zooming = true; // before this, moving two fingers together only moves the view
            oldSpan = Math.max(1, startSpan + Math.signum(lastSpan - startSpan) * slop);
        }
        float oldScale = scale;
        if (zooming && oldSpan > 0) {
            scale = Math.max(1f, Math.min(MAX_SCALE, scale * lastSpan / oldSpan));
        }
        // What was between the fingers stays there.
        left = lastX - (oldX - left) * scale / oldScale;
        top = lastY - (oldY - top) * scale / oldScale;
        apply();
    }

    private void apply() {
        left = Math.max(view.getWidth() * (1 - scale), Math.min(0, left));
        top = Math.max(view.getHeight() * (1 - scale), Math.min(0, top));
        view.setScaleX(scale);
        view.setScaleY(scale);
        view.setTranslationX(left);
        view.setTranslationY(top);
    }
}
