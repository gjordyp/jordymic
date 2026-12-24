package com.gabriel.jordymic

import android.Manifest
import android.content.Intent
import android.content.pm.PackageManager
import android.media.AudioManager
import android.os.Build
import android.os.Handler
import android.os.Looper
import android.provider.Settings
import android.view.WindowManager
import androidx.core.content.ContextCompat
import io.flutter.embedding.android.FlutterActivity
import io.flutter.embedding.engine.FlutterEngine
import io.flutter.plugin.common.MethodChannel
import java.util.concurrent.Executors

class MainActivity : FlutterActivity() {
    private val rede = Executors.newSingleThreadExecutor()
    private val tela = Handler(Looper.getMainLooper())
    private var permissao: MethodChannel.Result? = null

    private fun fundo(r: MethodChannel.Result, f: () -> Any?) = rede.execute {
        try { val v = f(); tela.post { r.success(v) } }
        catch (e: ErroTv) { tela.post { r.error(e.codigo, null, null) } }
        catch (_: Exception) { tela.post { r.error("sem_resposta", null, null) } }
    }

    private fun temMic() = ContextCompat.checkSelfPermission(this, Manifest.permission.RECORD_AUDIO) == PackageManager.PERMISSION_GRANTED

    override fun configureFlutterEngine(engine: FlutterEngine) {
        super.configureFlutterEngine(engine)
        val cofre = Cofre(applicationContext)
        MethodChannel(engine.dartExecutor.binaryMessenger, "jordymic").setMethodCallHandler { c, r ->
            when (c.method) {
                "procura" -> fundo(r) { Tv.procura().map { it + ("pareada" to if (cofre.le(it["ip"]!!) != null) "1" else "") } }
                "pedeCodigo" -> fundo(r) { Tv.pedeCodigo(c.arguments as String); null }
                "confirma" -> fundo(r) { val ip = c.argument<String>("ip")!!; cofre.guarda(ip, Tv.confirma(ip, c.argument<String>("codigo")!!)); null }
                "esquece" -> { cofre.esquece(c.arguments as String); r.success(null) }
                "permissao" -> if (temMic()) r.success(true) else {
                    permissao?.success(false); permissao = r
                    val l = mutableListOf(Manifest.permission.RECORD_AUDIO)
                    if (Build.VERSION.SDK_INT >= 33) l += Manifest.permission.POST_NOTIFICATIONS
                    requestPermissions(l.toTypedArray(), 7)
                }
                "liga" -> {
                    ContextCompat.startForegroundService(this, Intent(this, MicService::class.java)
                        .putExtra("ip", c.argument<String>("ip")).putExtra("rapido", c.argument<Boolean>("rapido") == true))
                    r.success(null)
                }
                "desliga" -> { stopService(Intent(this, MicService::class.java)); r.success(null) }
                "ajusta" -> {
                    Motor.ajusta(c.argument<Double>("ganho")!!.toFloat(), c.argument<Boolean>("anti")!!, c.argument<Boolean>("porta")!!, c.argument<Boolean>("mudo")!!)
                    r.success(null)
                }
                "tela" -> {
                    if (c.argument<Boolean>("acesa") == true) window.addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON)
                    else window.clearFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON)
                    window.attributes = window.attributes.apply {
                        screenBrightness = if (c.argument<Boolean>("travada") == true) 0.01f else WindowManager.LayoutParams.BRIGHTNESS_OVERRIDE_NONE
                    }
                    r.success(null)
                }
                "mede" -> fundo(r) { Motor.mede().toDouble() }
                "estado" -> {
                    val am = getSystemService(AUDIO_SERVICE) as AudioManager
                    r.success(mapOf("situacao" to MicService.situacao, "erro" to MicService.erro, "v" to Motor.estado().map { it.toDouble() },
                        "caixa" to MicService.caixa(am)?.productName?.toString()))
                }
                "limpaErro" -> { MicService.erro = null; r.success(null) }
                "abreBluetooth" -> { startActivity(Intent(Settings.ACTION_BLUETOOTH_SETTINGS)); r.success(null) }
                else -> r.notImplemented()
            }
        }
    }

    override fun onRequestPermissionsResult(c: Int, p: Array<out String>, g: IntArray) {
        super.onRequestPermissionsResult(c, p, g)
        if (c == 7) { permissao?.success(temMic()); permissao = null }
    }
}
