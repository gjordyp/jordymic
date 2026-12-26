#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <android/log.h>
#define JORDYMIC_APP
#define OCIOSO 500
#define PERIODO 240
#define printf(...) __android_log_print(ANDROID_LOG_INFO, "jordymic", __VA_ARGS__)
#define perror(o) __android_log_print(ANDROID_LOG_ERROR, "jordymic", "%s: %s", o, strerror(errno))
#include "../../jordymicd.c"
#include <aaudio/AAudio.h>
#include <jni.h>

static int16_t bloco[PERIODO * 2];
static int resto;
static volatile int caiu;

static void mistura_bloco(void) {
    static float m[PERIODO];
    memset(m, 0, sizeof m);
    pthread_mutex_lock(&trava);
    int varias = no_ar() > 1;
    for (int i = 0; i < N_VOZES; i++) if (vozes[i].ativa) soma_voz(&vozes[i], m);
    pthread_mutex_unlock(&trava);
    for (int i = 0; i < PERIODO; i++) bloco[i*2] = bloco[i*2+1] = limita(m[i], varias);
    resto = PERIODO;
}

/* O Android só dá a saída rápida quando é ele quem pede o som. */
static aaudio_data_callback_result_t pede(AAudioStream *a, void *u, void *dados, int32_t n) {
    (void)a; (void)u;
    int16_t *d = dados;
    while (n > 0) {
        if (!resto) mistura_bloco();
        int k = n < resto ? n : resto;
        memcpy(d, bloco + (PERIODO - resto) * 2, (size_t)k * 4);
        d += k * 2; n -= k; resto -= k;
    }
    return AAUDIO_CALLBACK_RESULT_CONTINUE;
}

static void erro(AAudioStream *a, void *u, aaudio_result_t r) { (void)a; (void)u; (void)r; caiu = 1; }

static AAudioStream *abre_som(void) {
    AAudioStreamBuilder *b; AAudioStream *a = NULL;
    if (AAudio_createStreamBuilder(&b)) return NULL;
    AAudioStreamBuilder_setFormat(b, AAUDIO_FORMAT_PCM_I16);
    AAudioStreamBuilder_setChannelCount(b, 2);
    AAudioStreamBuilder_setSampleRate(b, TAXA);
    AAudioStreamBuilder_setPerformanceMode(b, AAUDIO_PERFORMANCE_MODE_LOW_LATENCY);
    AAudioStreamBuilder_setDataCallback(b, pede, NULL);
    AAudioStreamBuilder_setErrorCallback(b, erro, NULL);
    if (AAudioStreamBuilder_openStream(b, &a) != AAUDIO_OK) a = NULL;
    AAudioStreamBuilder_delete(b);
    if (!a) return NULL;
    caiu = resto = 0;
    int32_t burst = AAudioStream_getFramesPerBurst(a), tam = AAudioStream_setBufferSizeInFrames(a, 2 * burst);
    if (AAudioStream_requestStart(a) != AAUDIO_OK) { AAudioStream_close(a); return NULL; }
    printf("som aberto: %s, burst %d, fila %d de %d", AAudioStream_getPerformanceMode(a) == AAUDIO_PERFORMANCE_MODE_LOW_LATENCY ? "rapido" : "lento", burst, tam, AAudioStream_getBufferCapacityInFrames(a));
    return a;
}

static void *toca(void *x) {
    (void)x;
    AAudioStream *a = NULL; int32_t xruns = 0;
    for (;;) {
        pthread_mutex_lock(&trava);
        if (!a) while (!no_ar()) pthread_cond_wait(&acorda, &trava);
        int n = no_ar();
        pthread_mutex_unlock(&trava);
        if (a && (!n || caiu)) {
            printf("som fechado: %d faltas, fila %d", AAudioStream_getXRunCount(a), AAudioStream_getBufferSizeInFrames(a));
            AAudioStream_requestStop(a); AAudioStream_close(a); a = NULL;
            continue;
        }
        if (!a) {
            a = abre_som(); xruns = 0;
            pthread_mutex_lock(&trava); ocupada = !a; pthread_mutex_unlock(&trava);
            if (!a) usleep(200000);
            continue;
        }
        usleep(50000);
        int32_t f = AAudioStream_getXRunCount(a);
        int64_t quadro_hw, ns, agora; struct timespec t;
        clock_gettime(CLOCK_MONOTONIC, &t); agora = t.tv_sec * 1000000000LL + t.tv_nsec;
        int64_t escrito = AAudioStream_getFramesWritten(a);
        float ms = (float)(escrito - AAudioStream_getFramesRead(a)) / 48.0f;
        if (AAudioStream_getTimestamp(a, CLOCK_MONOTONIC, &quadro_hw, &ns) == AAUDIO_OK) {
            float real = (float)(escrito - quadro_hw) / 48.0f - (float)(agora - ns) / 1e6f;
            if (real > 0 && real < 500) ms = real;
        }
        pthread_mutex_lock(&trava);
        saida_ms = saida_ms > 0 ? saida_ms + (ms - saida_ms) * 0.2f : ms;
        if (f > xruns) estouros += (uint32_t)(f - xruns);
        pthread_mutex_unlock(&trava);
        if (f > xruns) {
            xruns = f;
            int32_t tam = AAudioStream_getBufferSizeInFrames(a) + AAudioStream_getFramesPerBurst(a);
            if (tam <= 2880) AAudioStream_setBufferSizeInFrames(a, tam);
        }
    }
    return NULL;
}

#define J(t, n) JNIEXPORT t JNICALL Java_com_gabriel_jordymic_tv_Motor_##n

J(jboolean, roda)(JNIEnv *e, jclass c, jstring dir, jstring n) {
    (void)c;
    static int primeira = 1;
    const char *d = (*e)->GetStringUTFChars(e, dir, NULL), *t = (*e)->GetStringUTFChars(e, n, NULL);
    snprintf(arq_chaves, sizeof arq_chaves, "%s/chaves", d); snprintf(arq_novo, sizeof arq_novo, "%s.novo", arq_chaves);
    memset(nome, 0, sizeof nome); snprintf(nome, sizeof nome, "%s", t);
    (*e)->ReleaseStringUTFChars(e, dir, d); (*e)->ReleaseStringUTFChars(e, n, t);
    parar = 0; n_chaves = 0; memset(pend, 0, sizeof pend); memset(&par, 0, sizeof par);
    le_chaves();
    if (!escuta()) { close(sock); return JNI_FALSE; }
    if (primeira) { pthread_t th; pthread_create(&th, NULL, toca, NULL); primeira = 0; }
    printf("pronto na porta %d, %d celular(es) pareado(s)", PORTA, n_chaves);
    atende();
    for (int i = 0; i < N_VOZES; i++) encerra(&vozes[i], "receptor desligado");
    close(sock);
    return JNI_TRUE;
}

J(void, para)(JNIEnv *e, jclass c) { (void)e; (void)c; parar = 1; }
J(jstring, codigo)(JNIEnv *e, jclass c) { (void)c; return (*e)->NewStringUTF(e, par.ativo && !parar ? par.codigo : ""); }
J(jint, vozes)(JNIEnv *e, jclass c) { (void)e; (void)c; pthread_mutex_lock(&trava); int n = no_ar(); pthread_mutex_unlock(&trava); return n; }
