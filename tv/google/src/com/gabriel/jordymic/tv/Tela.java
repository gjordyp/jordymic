package com.gabriel.jordymic.tv;

import android.app.Activity;
import android.content.Intent;
import android.content.pm.PackageManager;
import android.graphics.Canvas;
import android.graphics.Paint;
import android.graphics.RadialGradient;
import android.graphics.RectF;
import android.graphics.Shader;
import android.graphics.Typeface;
import android.os.Bundle;
import android.view.KeyEvent;
import android.view.View;
import android.view.WindowManager;

public final class Tela extends Activity {
    private Quadro quadro;

    @Override
    protected void onCreate(Bundle b) {
        super.onCreate(b);
        getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        quadro = new Quadro();
        setContentView(quadro);
        startForegroundService(new Intent(this, Receptor.class));
    }

    @Override protected void onStart() { super.onStart(); Receptor.telaAberta = true; quadro.invalidate(); }
    @Override protected void onStop() { Receptor.telaAberta = false; super.onStop(); }

    @Override
    public boolean onKeyDown(int k, KeyEvent e) {
        if ((k == KeyEvent.KEYCODE_DPAD_CENTER || k == KeyEvent.KEYCODE_ENTER) && e.getRepeatCount() == 0) {
            Intent i = new Intent(this, Receptor.class);
            if (Receptor.ligado) stopService(i); else startForegroundService(i);
            quadro.invalidate();
            return true;
        }
        return super.onKeyDown(k, e);
    }

    private final class Quadro extends View {
        private static final int PALCO = 0xFF17110F, MADEIRA = 0xFF261C18, FIO = 0xFF45352D, LUZ = 0xFFFFE9CF, FRACA = 0xFFB59E8B, NOAR = 0xFFFF4B33, LAMPADA = 0xFFFFB84D;
        private final Paint p = new Paint(Paint.ANTI_ALIAS_FLAG);
        private final Typeface forte = Typeface.create("sans-serif-black", Typeface.NORMAL), meia = Typeface.create("sans-serif-medium", Typeface.NORMAL);
        private final String nome = Receptor.nome(Tela.this);
        private String versao = "";

        Quadro() {
            super(Tela.this);
            try { versao = "JordyMic TV v" + getPackageManager().getPackageInfo(getPackageName(), 0).versionName; } catch (PackageManager.NameNotFoundException e) { }
        }

        private void texto(Canvas c, String t, float x, float y, float tam, int cor, Typeface f, Paint.Align a) {
            p.setShader(null); p.setStyle(Paint.Style.FILL); p.setColor(cor); p.setTypeface(f); p.setTextAlign(a); p.setTextSize(tam);
            c.drawText(t, x, y, p);
        }

        private void caixa(Canvas c, float x, float y, float l, float a, float r, int cor) {
            p.setShader(null); p.setStyle(Paint.Style.FILL); p.setColor(cor);
            c.drawRoundRect(new RectF(x, y, x + l, y + a), r, r, p);
        }

        private void microfone(Canvas c, int cor, boolean aceso) {
            float x = 480, y = 500;
            if (aceso) {
                float g = 330 + 26 * (float) Math.sin(System.nanoTime() / 3e8);
                p.setStyle(Paint.Style.FILL); p.setColor(0xffffffff);
                p.setShader(new RadialGradient(x, y, g, cor & 0xffffff | 0x66000000, cor & 0xffffff, Shader.TileMode.CLAMP));
                c.drawCircle(x, y, g, p);
            }
            p.setShader(null); p.setStyle(Paint.Style.FILL); p.setColor(MADEIRA); c.drawCircle(x, y, 230, p);
            p.setStyle(Paint.Style.STROKE); p.setStrokeWidth(8); p.setColor(aceso ? cor : FIO); c.drawCircle(x, y, 230, p);
            caixa(c, x - 56, y - 140, 112, 190, 56, cor);
            p.setStyle(Paint.Style.STROKE); p.setStrokeWidth(20); p.setStrokeCap(Paint.Cap.ROUND); p.setColor(cor);
            c.drawArc(new RectF(x - 96, y - 96, x + 96, y + 96), 12, 156, false, p);
            c.drawLine(x, y + 98, x, y + 140, p);
            c.drawLine(x - 54, y + 142, x + 54, y + 142, p);
        }

        @Override
        protected void onDraw(Canvas c) {
            c.drawColor(PALCO);
            float e = Math.min(getWidth() / 1920f, getHeight() / 1080f);
            c.translate((getWidth() - 1920 * e) / 2, (getHeight() - 1080 * e) / 2);
            c.scale(e, e);
            boolean on = Receptor.ligado;
            String cod = on ? Motor.codigo() : "";
            int v = on ? Motor.vozes() : 0;
            microfone(c, v > 0 ? NOAR : on ? LAMPADA : FRACA, on);
            float x = 860;
            if (!cod.isEmpty()) {
                texto(c, "Digite no celular", x, 330, 72, LUZ, forte, Paint.Align.LEFT);
                for (int i = 0; i < 6; i++) {
                    float cx = x + i * 150 + (i > 2 ? 30 : 0);
                    caixa(c, cx, 410, 132, 180, 26, MADEIRA);
                    texto(c, cod.substring(i, i + 1), cx + 66, 540, 116, LAMPADA, forte, Paint.Align.CENTER);
                }
                texto(c, "Vale por 2 minutos e só pra esta conexão.", x, 670, 36, FRACA, meia, Paint.Align.LEFT);
            } else if (v > 0) {
                texto(c, v == 1 ? "1 microfone no ar" : v + " microfones no ar", x, 420, 80, LUZ, forte, Paint.Align.LEFT);
                texto(c, "Aperte a casinha e abra o YouTube.", x, 510, 42, FRACA, meia, Paint.Align.LEFT);
                texto(c, "A voz continua saindo por cima da música.", x, 570, 42, FRACA, meia, Paint.Align.LEFT);
            } else if (on) {
                texto(c, "Pronta pra cantar", x, 320, 80, LUZ, forte, Paint.Align.LEFT);
                String[] s = {"Abra o JordyMic no celular, no mesmo Wi-Fi", "Escolha a TV " + nome, "Aperte a casinha e abra o YouTube"};
                for (int i = 0; i < 3; i++) {
                    float y = 440 + i * 116;
                    p.setStyle(Paint.Style.FILL); p.setColor(LAMPADA); c.drawCircle(x + 36, y, 36, p);
                    texto(c, "" + (i + 1), x + 36, y + 14, 40, PALCO, forte, Paint.Align.CENTER);
                    texto(c, s[i], x + 104, y + 14, 40, LUZ, meia, Paint.Align.LEFT);
                }
            } else {
                texto(c, "Microfone desligado", x, 460, 80, LUZ, forte, Paint.Align.LEFT);
                texto(c, "Aperte OK pra ligar.", x, 550, 42, FRACA, meia, Paint.Align.LEFT);
            }
            texto(c, on ? "OK desliga o microfone   •   VOLTAR sai e deixa ligado" : "OK liga o microfone", 1820, 990, 30, FRACA, meia, Paint.Align.RIGHT);
            texto(c, versao, 100, 990, 30, FRACA, meia, Paint.Align.LEFT);
            if (Receptor.telaAberta) postInvalidateDelayed(v > 0 || on ? 50 : 300);
        }
    }
}
