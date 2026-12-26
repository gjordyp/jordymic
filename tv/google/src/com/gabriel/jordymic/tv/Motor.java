package com.gabriel.jordymic.tv;

final class Motor {
    static { System.loadLibrary("jordymic"); }

    static native boolean roda(String pasta, String nome);
    static native void para();
    static native String codigo();
    static native int vozes();
}
