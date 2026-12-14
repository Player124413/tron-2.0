package org.tron2.android;

import android.content.Context;
import android.content.SharedPreferences;

/** Shared geometry: x is in screen heights, negative values anchor to the right. */
final class TouchConfig {
    static final String[] LABEL={"MOVE","FIRE","JUMP","USE","RELOAD","PAUSE","CROUCH","DEFEND","PREV","NEXT","SUBS","1","2","3","4","5","6","MAIL","ZOOM","CAM","SKIP","•••","F1"};
    static final String[] NAME_EN={"Move","Fire","Jump","Use","Reload","Pause","Crouch","Defend","Previous weapon","Next weapon","Subroutines","Choice 1","Choice 2","Choice 3","Choice 4","Choice 5","Choice 6","Email","Zoom","Light-cycle camera","Skip cinematic","More controls","F1"};
    static final String[] NAME_RU={"Движение","Огонь","Прыжок","Использовать","Перезарядка","Пауза","Присесть","Защита","Предыдущее оружие","Следующее оружие","Подпрограммы","Ответ 1","Ответ 2","Ответ 3","Ответ 4","Ответ 5","Ответ 6","Почта","Приближение","Камера светоцикла","Пропуск сцены","Дополнительные кнопки","F1"};
    static final float[] X={.24f,-.18f,-.43f,-.43f,-.18f,-.14f,-.64f,-.64f,-.85f,-.85f,-.64f,.55f,.69f,.83f,.97f,1.11f,1.25f,-.42f,-.85f,-.64f,.45f,.27f,.40f};
    static final float[] Y={.73f,.66f,.80f,.55f,.39f,.16f,.83f,.63f,.82f,.65f,.18f,.16f,.16f,.16f,.16f,.16f,.16f,.18f,.48f,.40f,.32f,.16f,.16f};
    static final float[] R={.20f,.125f,.095f,.095f,.085f,.10f,.075f,.075f,.07f,.07f,.075f,.055f,.055f,.055f,.055f,.055f,.055f,.075f,.07f,.07f,.065f,.065f,.055f};
    static boolean secondary(int i) { return i==4 || i==6 || i==7 || i==8 || i==9 || i==10 || (i>=11 && i<=20) || i==22; }
    final SharedPreferences prefs;
    TouchConfig(Context c) { prefs=c.getSharedPreferences("touch_layout",Context.MODE_PRIVATE); }
    boolean enabled() { return prefs.getBoolean("enabled",true); }
    float x(int i) { return valid(prefs.getFloat("x"+i,X[i]), X[i],-4,4); }
    float y(int i) { return valid(prefs.getFloat("y"+i,Y[i]), Y[i],0,1); }
    float r(int i) { return valid(prefs.getFloat("r"+i,R[i]), R[i],.03f,.35f); }
    boolean visible(int i) { return prefs.getBoolean("v"+i,true); }
    private static float valid(float v,float fallback,float min,float max) { return Float.isNaN(v)||Float.isInfinite(v)||v<min||v>max ? fallback:v; }
    void setPosition(int i,float x,float y) { prefs.edit().putFloat("x"+i,x).putFloat("y"+i,y).apply(); }
    void setRadius(int i,float r) { prefs.edit().putFloat("r"+i,r).apply(); }
    void setVisible(int i,boolean v) { prefs.edit().putBoolean("v"+i,v).apply(); }
    void setEnabled(boolean v) { prefs.edit().putBoolean("enabled",v).apply(); }
    void reset() { boolean enabled=enabled(); prefs.edit().clear().putBoolean("enabled",enabled).apply(); }
    static float center(float x,float width,float height) { return x<0 ? width+x*height : x*height; }
    static float fitCenter(float x,float radius,float width) {
        if (width <= radius * 2) return width / 2;
        return Math.max(radius,Math.min(width-radius,x));
    }
    static float fitVertical(float y,float radius,float height) {
        if (height <= radius * 2) return height / 2;
        return Math.max(radius,Math.min(height-radius,y));
    }
}
