package com.gabriel.jordymic.tv;

import android.content.Context;
import android.net.wifi.p2p.WifiP2pManager;
import android.os.Handler;
import android.os.Looper;
import android.util.Log;

/** O espelhamento de tela da TCL larga o Wi-Fi por ~90 ms a cada 1,15 s pra esperar celular. Enquanto a voz está no ar, pede pra parar. */
final class Antena {
    private final Handler mao = new Handler(Looper.getMainLooper());
    private final WifiP2pManager p2p;
    private final WifiP2pManager.Channel canal;
    private boolean ativa, avisou;

    Antena(Context c) {
        p2p = (WifiP2pManager) c.getSystemService(Context.WIFI_P2P_SERVICE);
        canal = p2p == null ? null : p2p.initialize(c, Looper.getMainLooper(), null);
    }

    private final Runnable pede = new Runnable() {
        public void run() {
            if (!ativa) return;
            try {
                p2p.stopPeerDiscovery(canal, new WifiP2pManager.ActionListener() {
                    public void onSuccess() { conta("ok"); }
                    public void onFailure(int r) { conta("recusado " + r); }
                });
            } catch (RuntimeException e) { conta(e.toString()); return; }
            mao.postDelayed(this, 5000);
        }
    };

    private void conta(String r) { if (!avisou) Log.i("jordymic", "antena só no Wi-Fi: " + r); avisou = true; }

    void segura(boolean sim) {
        if (canal == null || sim == ativa) return;
        ativa = sim;
        avisou = false;
        mao.removeCallbacks(pede);
        if (sim) pede.run();
    }

    void fecha() { segura(false); if (canal != null && android.os.Build.VERSION.SDK_INT >= 27) canal.close(); }
}
