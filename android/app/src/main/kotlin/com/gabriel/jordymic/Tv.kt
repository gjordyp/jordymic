package com.gabriel.jordymic

import java.net.DatagramPacket
import java.net.DatagramSocket
import java.net.InetAddress
import java.net.NetworkInterface
import java.net.SocketTimeoutException
import java.security.SecureRandom
import javax.crypto.Mac
import javax.crypto.spec.SecretKeySpec

class ErroTv(val codigo: String) : Exception(codigo)

object Tv {
    const val PORTA = 47800

    private fun hmac(k: ByteArray, vararg m: ByteArray): ByteArray = Mac.getInstance("HmacSHA256").run {
        init(SecretKeySpec(k, "HmacSHA256")); m.forEach { update(it) }; doFinal()
    }

    private fun pacote(tipo: Int, d: ByteArray = ByteArray(0)) = "JMIC".toByteArray() + byteArrayOf(1, tipo.toByte()) + d

    private fun recebe(s: DatagramSocket): Triple<Int, ByteArray, String>? {
        val p = DatagramPacket(ByteArray(256), 256)
        s.receive(p)
        val b = p.data.copyOf(p.length)
        if (b.size < 6 || String(b, 0, 4, Charsets.US_ASCII) != "JMIC" || b[4].toInt() != 1) return null
        return Triple(b[5].toInt(), b.copyOfRange(6, b.size), p.address.hostAddress ?: "")
    }

    private fun pergunta(ip: String, envio: ByteArray, aceita: Int, tentativas: Int = 5, espera: Int = 400): ByteArray =
        DatagramSocket().use { s ->
            s.connect(InetAddress.getByName(ip), PORTA)
            s.soTimeout = espera
            repeat(tentativas) {
                try {
                    s.send(DatagramPacket(envio, envio.size))
                    val fim = System.nanoTime() + espera * 1_000_000L
                    while (System.nanoTime() < fim) {
                        val r = recebe(s) ?: continue
                        if (r.first == aceita) return r.second
                        if (r.first == 7) throw ErroTv(
                            when (r.second.firstOrNull()?.toInt()) { 1 -> "codigo_errado"; 2 -> "codigo_expirou"; 3 -> "nao_pareada"; else -> "espere" }
                        )
                    }
                } catch (_: SocketTimeoutException) {
                } catch (_: java.net.PortUnreachableException) { Thread.sleep(espera.toLong()) }
            }
            throw ErroTv("sem_resposta")
        }

    fun procura(): List<Map<String, String>> {
        val achadas = linkedMapOf<String, String>()
        val alvos = mutableSetOf<InetAddress>(InetAddress.getByName("255.255.255.255"))
        NetworkInterface.getNetworkInterfaces()?.toList().orEmpty().filter { it.isUp && !it.isLoopback }
            .forEach { n -> n.interfaceAddresses.mapNotNullTo(alvos) { it.broadcast } }
        DatagramSocket().use { s ->
            s.broadcast = true
            s.soTimeout = 250
            val env = pacote(1)
            repeat(5) {
                alvos.forEach { a -> try { s.send(DatagramPacket(env, env.size, a, PORTA)) } catch (_: Exception) {} }
                try {
                    while (true) {
                        val r = recebe(s) ?: continue
                        if (r.first == 2) achadas[r.third] = String(r.second, Charsets.UTF_8).trimEnd('\u0000')
                    }
                } catch (_: SocketTimeoutException) {}
            }
        }
        return achadas.map { mapOf("ip" to it.key, "nome" to it.value) }
    }

    private var nP = ByteArray(0)
    private var nT = ByteArray(0)

    fun pedeCodigo(ip: String) {
        nP = ByteArray(16).also { SecureRandom().nextBytes(it) }
        nT = pergunta(ip, pacote(3, nP), 4)
    }

    fun confirma(ip: String, codigo: String): ByteArray {
        val c = codigo.toByteArray()
        val chave = hmac(c, "chave".toByteArray(), nP, nT)
        val r = pergunta(ip, pacote(5, hmac(c, "fone".toByteArray(), nP, nT)), 6, tentativas = 1, espera = 2500)
        if (!r.contentEquals(hmac(chave, "ok".toByteArray()))) throw ErroTv("codigo_errado")
        return chave
    }

    fun sessao(ip: String, chave: ByteArray): ByteArray {
        val meu = ByteArray(16).also { SecureRandom().nextBytes(it) }
        val r = pergunta(ip, pacote(8, hmac(chave, "id".toByteArray()).copyOf(4) + meu), 9)
        if (r.size != 32 || !r.copyOf(16).contentEquals(meu)) throw ErroTv("sem_resposta")
        return hmac(chave, "sessao".toByteArray(), r)
    }
}
