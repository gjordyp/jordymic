package com.gabriel.jordymic

import android.content.Context
import android.security.keystore.KeyGenParameterSpec
import android.security.keystore.KeyProperties
import android.util.Base64
import java.security.KeyStore
import javax.crypto.Cipher
import javax.crypto.KeyGenerator
import javax.crypto.SecretKey
import javax.crypto.spec.GCMParameterSpec

class Cofre(ctx: Context) {
    private val prefs = ctx.getSharedPreferences("tvs", Context.MODE_PRIVATE)

    private fun mestra(): SecretKey {
        val ks = KeyStore.getInstance("AndroidKeyStore").apply { load(null) }
        (ks.getKey("jordymic", null) as? SecretKey)?.let { return it }
        return KeyGenerator.getInstance(KeyProperties.KEY_ALGORITHM_AES, "AndroidKeyStore").run {
            init(
                KeyGenParameterSpec.Builder("jordymic", KeyProperties.PURPOSE_ENCRYPT or KeyProperties.PURPOSE_DECRYPT)
                    .setBlockModes(KeyProperties.BLOCK_MODE_GCM)
                    .setEncryptionPaddings(KeyProperties.ENCRYPTION_PADDING_NONE).build()
            )
            generateKey()
        }
    }

    fun guarda(ip: String, chave: ByteArray) {
        val c = Cipher.getInstance("AES/GCM/NoPadding").apply { init(Cipher.ENCRYPT_MODE, mestra()) }
        prefs.edit().putString(ip, Base64.encodeToString(c.iv + c.doFinal(chave), Base64.NO_WRAP)).apply()
    }

    fun le(ip: String): ByteArray? = try {
        prefs.getString(ip, null)?.let {
            val b = Base64.decode(it, Base64.NO_WRAP)
            Cipher.getInstance("AES/GCM/NoPadding").run {
                init(Cipher.DECRYPT_MODE, mestra(), GCMParameterSpec(128, b, 0, 12))
                doFinal(b, 12, b.size - 12)
            }
        }
    } catch (_: Exception) { null }

    fun esquece(ip: String) = prefs.edit().remove(ip).apply()
}
