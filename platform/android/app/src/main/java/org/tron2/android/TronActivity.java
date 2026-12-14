package org.tron2.android;

import android.content.Intent;
import android.graphics.Canvas;
import android.graphics.Color;
import android.graphics.Paint;
import android.graphics.drawable.Drawable;
import android.view.View;
import android.view.ViewGroup;
import android.os.Bundle;
import android.util.Log;

import org.libsdl.app.SDLActivity;

import java.io.File;
import java.io.FileOutputStream;
import java.io.IOException;
import java.util.List;

/**
 * The game: SDLActivity, with the engine started in the folder that holds the data.
 *
 * The engine opens its files with relative names (engine.rez, game.rez, Movies/DisnLogo.bik, ...) and
 * also writes next to them (saves, profiles, the cache). The package is read only, so the data lives in
 * the internal files folder of the app, which is the working folder of the engine:
 * SDL_AndroidGetInternalStoragePath returns it.
 *
 * The data comes from the assets of the package (build.sh with TRON_GAME_DIR) or from the phone
 * (LauncherActivity, which copies the folder that the player picks). Without it the engine exits
 * before its first frame, so this activity shows the launcher instead of starting it.
 */
public class TronActivity extends SDLActivity {
    private static final String TAG = "Tron2";

    @Override
    protected String getMainSharedObject() {
        return getContext().getApplicationInfo().nativeLibraryDir + "/libmain.so";
    }

    @Override
    protected String[] getLibraries() {
        return new String[]{"SDL2", "main"};
    }

    /**
     * The arguments of the engine, the same ones that tools/release/linux-launcher.sh passes on the
     * desktop. Without them the client sees an empty resource list, CClientMgr::Init answers
     * LT_NOGAMERESOURCES and the process ends before the first frame: the app looks like it crashes
     * on the splash screen.
     *
     * The archives are relative names, and the engine opens them in the internal files folder that
     * GameData filled.
     */
    @Override
    protected String[] getArguments() {
        // The native client has no access to Android preferences. Bridge the launcher's
        // explicit/automatic language choice into the engine working directory before startup.
        String language = getSharedPreferences("launcher", MODE_PRIVATE).getString("language", "auto");
        boolean russian = "ru".equals(language) || ("auto".equals(language)
                && java.util.Locale.getDefault().getLanguage().equals("ru"));
        File languageFile = new File(GameData.folder(this), "launcher-language.txt");
        try (FileOutputStream out = new FileOutputStream(languageFile, false)) {
            out.write((russian ? "ru\n" : "en\n").getBytes(java.nio.charset.StandardCharsets.US_ASCII));
            Log.i(TAG, "Game language selected: " + (russian ? "Russian" : "English") + " (" + language + ")");
        } catch (IOException e) {
            Log.w(TAG, "Cannot store the selected game language", e);
        }

        java.util.ArrayList<String> args = new java.util.ArrayList<String>();
        java.util.Collections.addAll(args,
                "-rez", "GameDLL.rez",
                "-rez", "Gamep3.rez",
                "-rez", "Gamep4.rez",
                "-rez", "gamep5.rez",
                "-rez", "gamep6.rez");
        // Zog's Russian patch adds a separate archive through launchcmds.txt on Windows.
        // Android launches the engine directly, so pass the archive explicitly when imported.
        if (new File(GameData.folder(this), "russian.rez").isFile()) {
            java.util.Collections.addAll(args, "-rez", "russian.rez");
        }
        return args.toArray(new String[args.size()]);
    }

    // Set when the engine cannot start. SDL creates its native thread in onResume, so onResume holds
    // it back and shows the reason instead of letting the engine exit on a splash screen.
    private String mStartupError;

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        File dir = GameData.folder(this);

        // The data that the build put into the package, if any. A package built without it has none.
        try {
            GameData.stageFromAssets(this, dir);
        } catch (IOException e) {
            Log.e(TAG, "Cannot stage the game data into " + dir, e);
            mStartupError = "Cannot prepare the game data in " + dir + ": " + e.getMessage();
        }

        if (mStartupError == null) {
            List<String> missing = GameData.missing(dir);
            if (!missing.isEmpty()) {
                // No data: no reason to start the engine, which would exit before its first frame. The
                // launcher copies the files and comes back here.
                Log.i(TAG, "No game data yet: " + missing + ", asking the launcher");
                startActivity(new Intent(this, LauncherActivity.class));
                finish();
                return;
            }
        }

        super.onCreate(savedInstanceState);
        syncTouchConfig();
        if (mLayout != null) {
            // This view only draws; SDL's surface below it receives every touch.
            mLayout.addView(new ControlsView(), new ViewGroup.LayoutParams(
                    ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.MATCH_PARENT));
        }
    }

    private static native boolean nativeShowControls();
    private static native boolean nativeExpanded();
    private static native int nativeStickX();
    private static native int nativeStickY();
    private static native boolean nativeZoomOn();
    private static native void nativeSetControl(int index,float x,float y,float radius,boolean visible);
    private static native void nativeApplyControls(boolean enabled);
    private void syncTouchConfig() {
        TouchConfig config=new TouchConfig(this);
        for(int i=0;i<TouchConfig.LABEL.length;i++) nativeSetControl(i,config.x(i),config.y(i),config.r(i),config.visible(i));
        nativeApplyControls(config.enabled());
    }

    /** Transparent and non-interactive: SDL receives the real multi-touch events underneath. */
    private final class ControlsView extends View {
        private final Paint paint = new Paint(Paint.ANTI_ALIAS_FLAG);
        private final Drawable[] icons = {
                getDrawable(org.tron2.android.R.drawable.touch_fire),
                getDrawable(org.tron2.android.R.drawable.touch_jump),
                getDrawable(org.tron2.android.R.drawable.touch_use),
                getDrawable(org.tron2.android.R.drawable.touch_reload),
                getDrawable(org.tron2.android.R.drawable.touch_pause)
        };
        ControlsView() { super(TronActivity.this); setClickable(false); setFocusable(false); }

        private void ring(Canvas c, float x, float y, float r, int fillAlpha) {
            paint.setStyle(Paint.Style.FILL);
            paint.setColor(Color.argb(fillAlpha, 4, 32, 57));
            c.drawCircle(x, y, r, paint);
            paint.setStyle(Paint.Style.STROKE);
            paint.setStrokeWidth(Math.max(1.5f, getHeight() * .003f));
            paint.setColor(Color.argb(190, 68, 197, 255));
            c.drawCircle(x, y, r, paint);
            paint.setStrokeWidth(Math.max(1, getHeight() * .0015f));
            paint.setColor(Color.argb(100, 80, 192, 255));
            c.drawCircle(x, y, r * .86f, paint);
            paint.setStyle(Paint.Style.FILL);
        }
        private void button(Canvas c, int icon, float x, float y, float r) {
            ring(c, x, y, r, 112);
            int size = (int)(r * .78f);
            icons[icon].setBounds((int)x-size, (int)y-size, (int)x+size, (int)y+size);
            icons[icon].draw(c);
        }
        private void symbol(Canvas c, int index, float x, float y, float r) {
            float u=r*.46f;
            paint.setColor(Color.rgb(205, 244, 255));
            paint.setStrokeWidth(Math.max(2.2f, r*.105f));
            paint.setStrokeCap(Paint.Cap.ROUND);
            paint.setStrokeJoin(Paint.Join.ROUND);
            paint.setStyle(Paint.Style.STROKE);
            android.graphics.Path p=new android.graphics.Path();
            switch(index) {
                case 6: // crouching person
                    c.drawCircle(x+u*.25f,y-u*.48f,u*.24f,paint);
                    p.moveTo(x+u*.08f,y-u*.15f); p.lineTo(x-u*.25f,y+u*.10f); p.lineTo(x+u*.18f,y+u*.26f);
                    p.lineTo(x+u*.48f,y+u*.58f); p.moveTo(x+u*.10f,y+u*.25f); p.lineTo(x-u*.30f,y+u*.58f);
                    c.drawPath(p,paint); break;
                case 7: // shield
                    p.moveTo(x,y-u*.62f); p.lineTo(x+u*.52f,y-u*.38f); p.lineTo(x+u*.43f,y+u*.18f);
                    p.lineTo(x,y+u*.62f); p.lineTo(x-u*.43f,y+u*.18f); p.lineTo(x-u*.52f,y-u*.38f); p.close();
                    c.drawPath(p,paint); break;
                case 8: case 9: // previous / next
                    float dir=index==8 ? -1f : 1f;
                    c.drawLine(x-dir*u*.52f,y,x+dir*u*.48f,y,paint);
                    p.moveTo(x+dir*u*.12f,y-u*.38f); p.lineTo(x+dir*u*.52f,y); p.lineTo(x+dir*u*.12f,y+u*.38f);
                    c.drawPath(p,paint); break;
                case 10: // branching subroutines
                    c.drawLine(x-u*.42f,y,x+u*.28f,y-u*.42f,paint); c.drawLine(x-u*.42f,y,x+u*.28f,y+u*.42f,paint);
                    c.drawCircle(x-u*.48f,y,u*.16f,paint); c.drawCircle(x+u*.36f,y-u*.48f,u*.16f,paint); c.drawCircle(x+u*.36f,y+u*.48f,u*.16f,paint); break;
                case 17: // mail
                    c.drawRect(x-u*.58f,y-u*.38f,x+u*.58f,y+u*.40f,paint);
                    p.moveTo(x-u*.54f,y-u*.30f); p.lineTo(x,y+u*.08f); p.lineTo(x+u*.54f,y-u*.30f); c.drawPath(p,paint); break;
                case 18: // zoom / magnifier
                    c.drawCircle(x-u*.12f,y-u*.12f,u*.38f,paint); c.drawLine(x+u*.16f,y+u*.16f,x+u*.56f,y+u*.56f,paint); break;
                case 19: // camera
                    c.drawRoundRect(x-u*.58f,y-u*.30f,x+u*.58f,y+u*.42f,u*.08f,u*.08f,paint);
                    p.moveTo(x-u*.30f,y-u*.30f); p.lineTo(x-u*.12f,y-u*.50f); p.lineTo(x+u*.25f,y-u*.50f); p.lineTo(x+u*.40f,y-u*.30f);
                    c.drawPath(p,paint); c.drawCircle(x,y+u*.04f,u*.20f,paint); break;
                case 20: // skip
                    paint.setStyle(Paint.Style.FILL);
                    p.moveTo(x-u*.50f,y-u*.48f); p.lineTo(x+u*.08f,y); p.lineTo(x-u*.50f,y+u*.48f); p.close();
                    p.moveTo(x+u*.08f,y-u*.48f); p.lineTo(x+u*.62f,y); p.lineTo(x+u*.08f,y+u*.48f); p.close(); c.drawPath(p,paint); break;
                case 21: // more
                    paint.setStyle(Paint.Style.FILL);
                    c.drawCircle(x-u*.40f,y,u*.10f,paint); c.drawCircle(x,y,u*.10f,paint); c.drawCircle(x+u*.40f,y,u*.10f,paint); break;
            }
            paint.setStyle(Paint.Style.FILL);
        }
        @Override protected void onDraw(Canvas canvas) {
            super.onDraw(canvas);
            {
                boolean game=nativeShowControls();
                float h = getHeight(), w = getWidth();
                TouchConfig config=new TouchConfig(TronActivity.this);
                for(int i=0;i<TouchConfig.LABEL.length;i++) {
                    if(!game || !config.visible(i) || (TouchConfig.secondary(i) && !nativeExpanded())) continue;
                    float x=TouchConfig.center(config.x(i),w,h),y=config.y(i)*h,r=config.r(i)*h;
                    if(i==0) {
                        ring(canvas,x,y,r,70);
                        ring(canvas,x+nativeStickX()/1000f*r*.58f,y+nativeStickY()/1000f*r*.58f,r*.38f,155);
                    } else if(i<=5) button(canvas,i-1,x,y,r);
                    else {
                        ring(canvas,x,y,r,i==18 && nativeZoomOn() ? 190 : 112);
                        if(i>=11 && i<=16) {
                            paint.setColor(Color.WHITE); paint.setTextAlign(Paint.Align.CENTER);
                            paint.setTextSize(Math.max(12,Math.min(r*.62f,32))); paint.setStyle(Paint.Style.FILL);
                            canvas.drawText(TouchConfig.LABEL[i],x,y-(paint.ascent()+paint.descent())/2,paint);
                        } else symbol(canvas,i,x,y,r);
                    }
                }
            }
            postInvalidateDelayed(33);
        }
    }

    /**
     * A start that is still alive after twenty seconds is a start that worked: the engine loop is
     * running, so the fault of an older run stops being the answer to "what went wrong".
     */
    private final Runnable mClearOldFault = new Runnable() {
        @Override
        public void run() {
            LauncherActivity.clearFaultFlag(TronActivity.this);
            Log.i(TAG, "The engine is up: the old fault is cleared");
        }
    };

    @Override
    protected void onResume() {
        if (mStartupError != null) {
            // No super.onResume(): without it SDL never creates its thread, and the engine never runs
            // with an incomplete set of archives, which is an exit that the system reports as a crash.
            final String message = mStartupError;
            mStartupError = null;
            showStartupError(message);
            return;
        }
        super.onResume();
        getWindow().getDecorView().postDelayed(mClearOldFault, 20000);
    }

    @Override
    protected void onPause() {
        getWindow().getDecorView().removeCallbacks(mClearOldFault);
        super.onPause();
    }

    /** Shows the reason on the device: a native exit has no message of its own. */
    private void showStartupError(final String message) {
        runOnUiThread(new Runnable() {
            @Override
            public void run() {
                new android.app.AlertDialog.Builder(TronActivity.this)
                        .setTitle("Tron 2.0")
                        .setMessage(message)
                        .setPositiveButton("Exit", new android.content.DialogInterface.OnClickListener() {
                            @Override
                            public void onClick(android.content.DialogInterface dialog, int which) {
                                finish();
                            }
                        })
                        .show();
            }
        });
    }
}
