package com.gabriel.jordymic

object Motor {
    init { System.loadLibrary("jordymic") }
    external fun liga(local: Boolean, idMic: Int, idSaida: Int, chamada: Boolean): Int
    external fun desliga()
    external fun sessaoTv(ip: String, porta: Int, chave: ByteArray): Boolean
    external fun ajusta(ganho: Float, anti: Boolean, porta: Boolean, mudo: Boolean)
    external fun mede(): Float
    external fun estado(): FloatArray
}
