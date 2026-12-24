package com.gabriel.jordymic

import android.app.Notification
import android.app.NotificationChannel
import android.app.NotificationManager
import android.app.PendingIntent
import android.app.Service
import android.content.Context
import android.content.Intent
import android.content.pm.ServiceInfo
import android.media.AudioDeviceCallback
import android.media.AudioDeviceInfo
import android.media.AudioManager
import android.net.wifi.WifiManager
import android.os.Build
import android.os.Handler
import android.os.Looper
import android.os.PowerManager
import androidx.core.app.NotificationCompat
import androidx.core.app.ServiceCompat

class MicService : Service() {
    companion object {
        const val PARAR = "parar"
        @Volatile var situacao = "desligado"
        @Volatile var erro: String? = null

        fun caixa(am: AudioManager): AudioDeviceInfo? {
            val ordem = listOf(
                AudioDeviceInfo.TYPE_BLUETOOTH_A2DP, 27, 26,
                AudioDeviceInfo.TYPE_WIRED_HEADPHONES, AudioDeviceInfo.TYPE_WIRED_HEADSET,
                AudioDeviceInfo.TYPE_USB_HEADSET, AudioDeviceInfo.TYPE_USB_DEVICE, AudioDeviceInfo.TYPE_LINE_ANALOG
            )
            return am.getDevices(AudioManager.GET_DEVICES_OUTPUTS).filter { it.type in ordem }.minByOrNull { ordem.indexOf(it.type) }
        }
    }

    private val am by lazy { getSystemService(AUDIO_SERVICE) as AudioManager }
    private var wake: PowerManager.WakeLock? = null
    private var wifi: WifiManager.WifiLock? = null
    @Volatile private var vigia: Thread? = null
    private var local = false
    private var rapido = false
    private var emChamada = false
    private var idSaida = 0

    private val aparelhos = object : AudioDeviceCallback() {
        override fun onAudioDevicesRemoved(r: Array<out AudioDeviceInfo>) {
            if (local && r.any { it.id == idSaida }) falha("caixa_saiu")
        }
    }

    override fun onBind(i: Intent?) = null

    override fun onStartCommand(i: Intent?, flags: Int, id: Int): Int {
        if (i == null || i.action == PARAR) { stopSelf(); return START_NOT_STICKY }
        try {
            ServiceCompat.startForeground(this, 1, aviso(), if (Build.VERSION.SDK_INT >= 30) ServiceInfo.FOREGROUND_SERVICE_TYPE_MICROPHONE else 0)
        } catch (_: Exception) { falha("sem_microfone"); return START_NOT_STICKY }
        rapido = i.getBooleanExtra("rapido", false)
        liga(i.getStringExtra("ip"))
        return START_NOT_STICKY
    }

    private fun aviso(): Notification {
        val nm = getSystemService(NOTIFICATION_SERVICE) as NotificationManager
        nm.createNotificationChannel(NotificationChannel("mic", "Microfone ligado", NotificationManager.IMPORTANCE_LOW))
        val f = PendingIntent.FLAG_IMMUTABLE
        return NotificationCompat.Builder(this, "mic").setSmallIcon(R.drawable.ic_mic).setContentTitle("Microfone no ar")
            .setContentText("Sua voz está saindo no som").setOngoing(true)
            .setContentIntent(PendingIntent.getActivity(this, 0, Intent(this, MainActivity::class.java).addFlags(Intent.FLAG_ACTIVITY_SINGLE_TOP), f))
            .addAction(0, "Desligar", PendingIntent.getService(this, 1, Intent(this, MicService::class.java).setAction(PARAR), f)).build()
    }

    @Suppress("DEPRECATION")
    private fun liga(ip: String?) {
        vigia?.interrupt(); erro = null; situacao = "conectando"; local = ip == null
        if (wake == null) wake = (getSystemService(POWER_SERVICE) as PowerManager).newWakeLock(PowerManager.PARTIAL_WAKE_LOCK, "jordymic:mic").apply { acquire(4 * 60 * 60 * 1000L) }
        if (!local && wifi == null) {
            val modo = if (Build.VERSION.SDK_INT >= 29) WifiManager.WIFI_MODE_FULL_LOW_LATENCY else WifiManager.WIFI_MODE_FULL_HIGH_PERF
            wifi = (applicationContext.getSystemService(Context.WIFI_SERVICE) as WifiManager).createWifiLock(modo, "jordymic").apply { acquire() }
        }
        am.unregisterAudioDeviceCallback(aparelhos)
        am.registerAudioDeviceCallback(aparelhos, Handler(Looper.getMainLooper()))
        val t = Thread { cuida(ip) }
        vigia = t; t.start()
    }

    private fun cuida(ip: String?) {
        fun minha() = vigia === Thread.currentThread() && !Thread.currentThread().isInterrupted
        try {
            val chave = ip?.let { Cofre(this).le(it) ?: throw ErroTv("nao_pareada") }
            if (ip != null) Motor.sessaoTv(ip, Tv.PORTA, Tv.sessao(ip, chave!!))
            var sessao = System.currentTimeMillis()
            val mic = am.getDevices(AudioManager.GET_DEVICES_INPUTS).firstOrNull { it.type == AudioDeviceInfo.TYPE_BUILTIN_MIC }?.id ?: 0
            if (local) idSaida = (if (rapido) canalDeChamada() else caixa(am)?.id) ?: throw ErroTv(if (rapido) "sem_modo_rapido" else "sem_caixa")
            fun abre() { when (Motor.liga(local, mic, idSaida, local && rapido)) { 1 -> throw ErroTv("sem_microfone"); 2 -> throw ErroTv("sem_caixa") } }
            abre()
            if (ip != null) Motor.sessaoTv(ip, Tv.PORTA, Tv.sessao(ip, chave!!))
            if (!minha()) return
            situacao = "no_ar"
            while (minha()) {
                Thread.sleep(250)
                val e = Motor.estado()
                if (e[2] > 0) { abre(); if (ip != null) Motor.sessaoTv(ip, Tv.PORTA, Tv.sessao(ip, chave!!)); sessao = System.currentTimeMillis() }
                if (ip != null && e[9] > 1500 && System.currentTimeMillis() - sessao > 1500) {
                    situacao = "reconectando"
                    try { Motor.sessaoTv(ip, Tv.PORTA, Tv.sessao(ip, chave!!)) } catch (x: ErroTv) { if (x.codigo == "nao_pareada") throw x }
                    sessao = System.currentTimeMillis()
                } else if (e[9] < 1500) situacao = "no_ar"
            }
        } catch (_: InterruptedException) {
        } catch (x: ErroTv) { if (minha()) falha(x.codigo)
        } catch (_: Exception) { if (minha()) falha("sem_resposta") }
    }

    private fun canalDeChamada(): Int? {
        if (Build.VERSION.SDK_INT < 31) return null
        val tipos = listOf(AudioDeviceInfo.TYPE_BLE_HEADSET, AudioDeviceInfo.TYPE_BLE_SPEAKER, AudioDeviceInfo.TYPE_BLUETOOTH_SCO)
        val alvo = am.availableCommunicationDevices.filter { it.type in tipos }.minByOrNull { tipos.indexOf(it.type) } ?: return null
        emChamada = true
        am.mode = AudioManager.MODE_IN_COMMUNICATION
        if (!am.setCommunicationDevice(alvo)) return null
        repeat(50) {
            if (am.communicationDevice?.id == alvo.id) return alvo.id
            Thread.sleep(100)
        }
        return null
    }

    private fun saiDaChamada() {
        if (!emChamada || Build.VERSION.SDK_INT < 31) return
        emChamada = false
        am.clearCommunicationDevice()
        am.mode = AudioManager.MODE_NORMAL
    }

    private fun falha(c: String) { erro = c; Handler(Looper.getMainLooper()).post { stopSelf() } }

    override fun onDestroy() {
        val t = vigia; vigia = null; t?.interrupt(); t?.join(3000)
        Motor.desliga(); saiDaChamada(); situacao = "desligado"
        am.unregisterAudioDeviceCallback(aparelhos)
        wifi?.takeIf { it.isHeld }?.release(); wake?.takeIf { it.isHeld }?.release(); wifi = null; wake = null
        super.onDestroy()
    }
}
