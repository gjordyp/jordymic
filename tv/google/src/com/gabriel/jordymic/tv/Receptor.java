package com.gabriel.jordymic.tv;

import android.app.Notification;
import android.app.NotificationChannel;
import android.app.NotificationManager;
import android.app.PendingIntent;
import android.app.Service;
import android.content.Context;
import android.content.Intent;
import android.content.pm.ServiceInfo;
import android.net.wifi.WifiManager;
import android.os.Build;
import android.os.Handler;
import android.os.IBinder;
import android.os.Looper;
import android.provider.Settings;
import android.widget.Toast;

/** Mantém o receptor vivo com qualquer app na frente. Não pede foco de áudio: a voz soma com o YouTube em vez de pausar. */
public final class Receptor extends Service {
    static volatile boolean ligado, telaAberta;
    private final Handler mao = new Handler(Looper.getMainLooper());
    private WifiManager.WifiLock wifi;
    private WifiManager.MulticastLock multicast;
    private Thread motor;
    private Antena antena;

    private final Runnable vigia = new Runnable() {
        public void run() {
            antena.segura(Motor.vozes() > 0);
            String c = Motor.codigo();
            if (!c.isEmpty() && !telaAberta) Toast.makeText(Receptor.this, "JordyMic: código " + c, Toast.LENGTH_LONG).show();
            mao.postDelayed(this, c.isEmpty() ? 500 : 4000);
        }
    };

    static String nome(Context c) {
        String n = Settings.Global.getString(c.getContentResolver(), Settings.Global.DEVICE_NAME);
        n = n == null || n.trim().isEmpty() ? Build.MODEL : n.trim();
        while (n.getBytes(java.nio.charset.StandardCharsets.UTF_8).length > 31) n = n.substring(0, n.length() - 1);
        return n;
    }

    @Override public IBinder onBind(Intent i) { return null; }

    @Override
    public int onStartCommand(Intent i, int f, int id) {
        NotificationManager nm = getSystemService(NotificationManager.class);
        nm.createNotificationChannel(new NotificationChannel("receptor", "Receptor de voz", NotificationManager.IMPORTANCE_LOW));
        Notification n = new Notification.Builder(this, "receptor").setSmallIcon(R.mipmap.icone).setContentTitle("JordyMic ligado")
            .setContentText("A TV está pronta pra receber a voz").setOngoing(true)
            .setContentIntent(PendingIntent.getActivity(this, 0, new Intent(this, Tela.class), PendingIntent.FLAG_IMMUTABLE)).build();
        if (Build.VERSION.SDK_INT >= 29) startForeground(1, n, ServiceInfo.FOREGROUND_SERVICE_TYPE_MEDIA_PLAYBACK); else startForeground(1, n);
        if (motor != null) return START_STICKY;
        WifiManager wm = (WifiManager) getApplicationContext().getSystemService(WIFI_SERVICE);
        multicast = wm.createMulticastLock("jordymic");
        multicast.acquire();
        wifi = wm.createWifiLock(WifiManager.WIFI_MODE_FULL_HIGH_PERF, "jordymic");
        wifi.acquire();
        antena = new Antena(this);
        ligado = true;
        motor = new Thread(() -> {
            if (!Motor.roda(getFilesDir().getPath(), nome(this))) mao.post(this::stopSelf);
        }, "receptor");
        motor.setPriority(Thread.MAX_PRIORITY);
        motor.start();
        mao.post(vigia);
        return START_STICKY;
    }

    @Override
    public void onDestroy() {
        mao.removeCallbacks(vigia);
        ligado = false;
        Motor.para();
        try { if (motor != null) motor.join(1500); } catch (InterruptedException e) { Thread.currentThread().interrupt(); }
        if (antena != null) antena.fecha();
        if (wifi != null) wifi.release();
        if (multicast != null) multicast.release();
        super.onDestroy();
    }
}
