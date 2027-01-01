package com.example.projectm.visualizer;

import android.content.Context;
import android.graphics.Canvas;
import android.graphics.PorterDuff;
import android.graphics.PorterDuffColorFilter;
import android.graphics.Typeface;
import android.util.AttributeSet;
import android.widget.TextView;

/**
 * Text as a camcorder prints it on the tape: capitals with a black edge and the colours a little
 * out of line. The same letters as in Living Grid. Characters the font lacks come from Android's.
 */
public class TapeText extends TextView {
    private static final int EDGE = 0, RED = 1, BLUE = 2;
    private static final PorterDuffColorFilter[] INK = {
            new PorterDuffColorFilter(0xB0000000, PorterDuff.Mode.SRC_IN),
            new PorterDuffColorFilter(0x99FF1A40, PorterDuff.Mode.SRC_IN),
            new PorterDuffColorFilter(0x990DA6FF, PorterDuff.Mode.SRC_IN)};
    /** What is drawn under the letters: ink, then right and down in pixels of the 16-line font. */
    private static final float[][] UNDER = {{EDGE, -.65f, 0}, {EDGE, 1.05f, 0}, {EDGE, .2f, -.65f}, {EDGE, .2f, .65f},
            {EDGE, .8f, .75f}, {RED, -.45f, 0}, {BLUE, .6f, 0}};
    private static Typeface font;
    private boolean plain;

    public TapeText(Context context) { this(context, null); }

    public TapeText(Context context, AttributeSet attrs) {
        super(context, attrs);
        if (font == null) font = Typeface.createFromAsset(context.getAssets(), "fonts/tape.ttf");
        setTypeface(font);
        setIncludeFontPadding(false);
        setAllCaps(true);
    }

    /** Being one line replaces the capitals, in Android's own code: put them back. */
    @Override
    public void setSingleLine(boolean singleLine) {
        super.setSingleLine(singleLine);
        setAllCaps(true);
    }

    /** Only the letters, for dark text on a light bar. */
    void setPlain(boolean plain) {
        if (this.plain == plain) return;
        this.plain = plain;
        invalidate();
    }

    @Override
    protected void onDraw(Canvas canvas) {
        if (!plain) {
            float pixel = getTextSize() / 16;
            for (float[] under : UNDER) {
                getPaint().setColorFilter(INK[(int) under[0]]);
                canvas.save();
                canvas.translate(under[1] * pixel, under[2] * pixel);
                super.onDraw(canvas);
                canvas.restore();
            }
            getPaint().setColorFilter(null);
        }
        super.onDraw(canvas);
    }
}
