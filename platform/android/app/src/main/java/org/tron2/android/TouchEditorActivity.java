package org.tron2.android;

import android.app.Activity;
import android.os.Bundle;
import android.graphics.Canvas;
import android.graphics.Color;
import android.graphics.Paint;
import android.view.MotionEvent;
import android.view.View;
import android.widget.Button;
import android.widget.CheckBox;
import android.widget.FrameLayout;
import android.widget.LinearLayout;
import android.widget.SeekBar;
import android.widget.TextView;

/** Landscape layout editor; hidden controls remain selectable as dashed circles. */
public final class TouchEditorActivity extends Activity {
    private TouchConfig config;
    private int selected=0;
    private Editor editor;
    private TextView title;
    private CheckBox visible;
    private SeekBar size;
    private boolean updating;
    private boolean ru() { return getSharedPreferences("launcher",MODE_PRIVATE).getString("language", "auto").equals("ru") || (getSharedPreferences("launcher",MODE_PRIVATE).getString("language", "auto").equals("auto") && java.util.Locale.getDefault().getLanguage().equals("ru")); }
    private String tr(String en,String russian) { return ru()?russian:en; }
    @Override public void onCreate(Bundle b) {
        super.onCreate(b); config=new TouchConfig(this);
        FrameLayout root=new FrameLayout(this); editor=new Editor(); root.addView(editor);
        LinearLayout bar=new LinearLayout(this); bar.setOrientation(LinearLayout.HORIZONTAL); bar.setBackgroundColor(0xdd071522);
        title=new TextView(this); title.setTextColor(Color.WHITE); bar.addView(title);
        visible=new CheckBox(this); visible.setText(tr("Visible","Видимая")); visible.setTextColor(Color.WHITE); bar.addView(visible);
        size=new SeekBar(this); bar.addView(size,new LinearLayout.LayoutParams(dp(150),-2)); size.setMax(320);
        Button reset=new Button(this); reset.setText(tr("Reset","Сброс")); bar.addView(reset);
        Button done=new Button(this); done.setText(tr("Done","Готово")); bar.addView(done);
        android.widget.HorizontalScrollView scroll=new android.widget.HorizontalScrollView(this);
        scroll.addView(bar); root.addView(scroll,new FrameLayout.LayoutParams(-1,-2,android.view.Gravity.BOTTOM)); setContentView(root);
        visible.setOnCheckedChangeListener((v,checked)->{ if(!updating){config.setVisible(selected,checked);editor.invalidate();} });
        size.setOnSeekBarChangeListener(new SeekBar.OnSeekBarChangeListener(){ public void onStartTrackingTouch(SeekBar s){} public void onStopTrackingTouch(SeekBar s){} public void onProgressChanged(SeekBar s,int p,boolean user){if(user){config.setRadius(selected,(p+30)/1000f);editor.invalidate();}} });
        reset.setOnClickListener(v->{config.reset(); updateSelection(); editor.invalidate();});
        done.setOnClickListener(v->finish()); updateSelection();
    }
    private int dp(int n){return (int)(n*getResources().getDisplayMetrics().density);}
    private void updateSelection(){ updating=true; title.setText(tr("Drag • ","Перетащите • ")+(ru()?TouchConfig.NAME_RU[selected]:TouchConfig.NAME_EN[selected])); visible.setChecked(config.visible(selected)); size.setProgress((int)(config.r(selected)*1000)-30); updating=false; }
    private final class Editor extends View {
        private final Paint p=new Paint(3); private boolean dragging;
        Editor(){super(TouchEditorActivity.this);setBackgroundColor(Color.rgb(7,21,34));}
        @Override protected void onDraw(Canvas c){super.onDraw(c); float w=getWidth(),h=getHeight();
            for(int i=0;i<TouchConfig.LABEL.length;i++){float r=config.r(i)*h,x=TouchConfig.fitCenter(TouchConfig.center(config.x(i),w,h),r,w),y=TouchConfig.fitVertical(config.y(i)*h,r,h);
                p.setStyle(Paint.Style.FILL);p.setColor(config.visible(i)?0x8855bbff:0x44333333);c.drawCircle(x,y,r,p);
                p.setStyle(Paint.Style.STROKE);p.setStrokeWidth(i==selected?4:2);p.setColor(i==selected?Color.YELLOW:Color.CYAN);c.drawCircle(x,y,r,p);
                p.setStyle(Paint.Style.FILL);p.setColor(Color.WHITE);p.setTextAlign(Paint.Align.CENTER);p.setTextSize(Math.max(12,Math.min(r*.45f,24)));c.drawText(TouchConfig.LABEL[i],x,y+5,p);
            }}
        @Override public boolean onTouchEvent(MotionEvent e){float w=getWidth(),h=getHeight(); if(h<=0)return false;
            if(e.getActionMasked()==MotionEvent.ACTION_DOWN){float best=Float.MAX_VALUE; int found=-1; for(int i=0;i<TouchConfig.LABEL.length;i++){float r=config.r(i)*h,x=TouchConfig.fitCenter(TouchConfig.center(config.x(i),w,h),r,w),y=TouchConfig.fitVertical(config.y(i)*h,r,h); float d=(float)Math.hypot(e.getX()-x,e.getY()-y); if(d<=config.r(i)*h && d<best){best=d;found=i;}} if(found<0)return false;selected=found; dragging=true;updateSelection();invalidate();return true;}
            if(e.getActionMasked()==MotionEvent.ACTION_MOVE && dragging){float r=config.r(selected);float x=Math.max(r,Math.min(w/h-r,e.getX()/h));float y=Math.max(r,Math.min(1-r,e.getY()/h));config.setPosition(selected,x,y);invalidate();return true;}
            if(e.getActionMasked()==MotionEvent.ACTION_UP || e.getActionMasked()==MotionEvent.ACTION_CANCEL){dragging=false;return true;} return dragging;
        }
    }
}
