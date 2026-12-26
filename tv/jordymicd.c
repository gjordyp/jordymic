#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <math.h>
#include <poll.h>
#include <pthread.h>
#include <sched.h>
#include <signal.h>
#ifndef JORDYMIC_APP
#include <sound/asound.h>
#endif
#include <stdio.h>
#include <stdlib.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>
#include "sha256.h"

#define PORTA 47800
#define TAXA 48000
#define QUADRO 240
#ifndef PERIODO
#define PERIODO 480
#endif
#define BUFFER_HW 1920
#define ALVO_HW 1200
#define ANEL 64
#define MAX_CHAVES 8
#ifndef OCIOSO
#define OCIOSO -1
#endif
#define N_VOZES 4
#ifdef JORDYMIC_APP
static char arq_chaves[256], arq_novo[264];
#define ARQ_CHAVES arq_chaves
#define ARQ_NOVO arq_novo
#else
#define DIR_DADOS "/var/lib/jordymic"
#define ARQ_CHAVES DIR_DADOS "/chaves"
#define ARQ_NOVO ARQ_CHAVES ".novo"
#endif

enum { PROCURA = 1, AQUI, PAREAR, DESAFIO_PAR, PROVA, PAREADO, RECUSADO, OLA, DESAFIO, AUDIO, ESTADO, FIM };

#ifndef JORDYMIC_APP
static const char *dispositivo = "/dev/snd/pcmC0D7p";
#endif
static char nome[32] = "TV LG";
static int sock;
static uint8_t chaves[MAX_CHAVES][32];
static int n_chaves;

static struct { int ativo; int tentativas; uint64_t criado, mostrado; char codigo[7]; uint8_t nP[16], nT[16]; struct sockaddr_in de; } par;
static struct { int ativo; uint8_t chave[32], id[4], nP[16], nT[16]; } pend[MAX_CHAVES];

static pthread_mutex_t trava = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t acorda = PTHREAD_COND_INITIALIZER;
static struct voz {
    int ativa, geracao;
    uint8_t chave[32], id[4];
    struct sockaddr_in de;
    uint32_t ultimo_seq, base_seq, ts, perdidos, recebidos, faltas, emendas, maior_vao;
    uint64_t ultimo_ms;
    float fila_ms, pico_ms;
    int16_t anel[ANEL][QUADRO];
    uint32_t dono[ANEL];
    uint8_t tem[ANEL];
    int ger, pos, resto, enchendo, buracos;
    uint32_t prox;
    uint64_t ult_emenda;
    float hist[4], media;
    double frac;
    int16_t bloco[QUADRO], anterior[QUADRO];
} vozes[N_VOZES];
static int ocupada;
static volatile int parar;
static float saida_ms;
static uint32_t estouros;

static int no_ar(void) {
    int n = 0;
    for (int i = 0; i < N_VOZES; i++) n += vozes[i].ativa;
    return n;
}

static uint64_t agora_ms(void) {
    struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t);
    return (uint64_t)t.tv_sec * 1000 + t.tv_nsec / 1000000;
}

static void aleatorio(void *p, size_t n) {
    int f = open("/dev/urandom", O_RDONLY | O_CLOEXEC);
    if (f < 0 || read(f, p, n) != (ssize_t)n) { perror("urandom"); exit(1); }
    close(f);
}

static void p32(uint8_t *p, uint32_t v) { for (int i = 0; i < 4; i++) p[i] = (uint8_t)(v >> (8 * i)); }
static void p16(uint8_t *p, uint32_t v) { if (v > 65535) v = 65535; p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); }
static uint32_t g32(const uint8_t *p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }

static void deriva(const uint8_t *k, size_t kl, const char *rotulo, const uint8_t nP[16], const uint8_t nT[16], uint8_t out[32]) {
    uint8_t n[32]; memcpy(n, nP, 16); memcpy(n + 16, nT, 16);
    hmac256(k, kl, rotulo, strlen(rotulo), n, 32, out);
}

static void envia(const struct sockaddr_in *para, uint8_t tipo, const void *d, size_t n) {
    uint8_t b[128] = {'J','M','I','C',1,tipo};
    if (n) memcpy(b + 6, d, n);
    sendto(sock, b, 6 + n, 0, (const struct sockaddr *)para, sizeof *para);
}

static void le_chaves(void) {
    int f = open(ARQ_CHAVES, O_RDONLY | O_CLOEXEC);
    if (f < 0) return;
    while (n_chaves < MAX_CHAVES && read(f, chaves[n_chaves], 32) == 32) n_chaves++;
    close(f);
}

static void grava_chave(const uint8_t k[32]) {
    if (n_chaves == MAX_CHAVES) { memmove(chaves[0], chaves[1], 32 * (MAX_CHAVES - 1)); n_chaves--; memset(pend, 0, sizeof pend); }
    memcpy(chaves[n_chaves++], k, 32);
#ifndef JORDYMIC_APP
    mkdir(DIR_DADOS, 0700);
#endif
    int f = open(ARQ_NOVO, O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0600);
    if (f < 0) { perror("chaves"); return; }
    ssize_t t = 32 * n_chaves;
    int ok = write(f, chaves, t) == t && fsync(f) == 0;
    close(f);
    if (ok) rename(ARQ_NOVO, ARQ_CHAVES);
}

#ifdef JORDYMIC_APP
static void mostra_codigo(const char *codigo) { (void)codigo; }
#else
static void mostra_codigo(const char *codigo) {
    char cmd[320];
    snprintf(cmd, sizeof cmd,
        "(sleep 2) | luna-send -n 1 luna://com.webos.notification/createToast "
        "'{\"sourceId\":\"webosbrew\",\"message\":\"JordyMic: codigo %s\"}' >/dev/null 2>&1", codigo);
    if (fork() == 0) { execl("/bin/sh", "sh", "-c", cmd, (char *)NULL); _exit(127); }
}
#endif

/* ---------- saída de som ---------- */

#ifndef JORDYMIC_APP
static void hw_so(struct snd_pcm_hw_params *p, int k, unsigned v) {
    struct snd_interval *i = &p->intervals[k - SNDRV_PCM_HW_PARAM_FIRST_INTERVAL];
    i->min = i->max = v; i->integer = 1;
}
static void hw_mask(struct snd_pcm_hw_params *p, int k, unsigned bit) {
    struct snd_mask *m = &p->masks[k - SNDRV_PCM_HW_PARAM_FIRST_MASK];
    memset(m, 0, sizeof *m); m->bits[bit >> 5] = 1u << (bit & 31);
}

static int abre_pcm(void) {
    int f = open(dispositivo, O_RDWR | O_NONBLOCK | O_CLOEXEC);
    if (f < 0) return -1;
    struct snd_pcm_hw_params h; memset(&h, 0, sizeof h);
    for (int i = 0; i <= SNDRV_PCM_HW_PARAM_LAST_MASK - SNDRV_PCM_HW_PARAM_FIRST_MASK; i++) memset(&h.masks[i], 0xff, sizeof h.masks[i]);
    for (int i = 0; i <= SNDRV_PCM_HW_PARAM_LAST_INTERVAL - SNDRV_PCM_HW_PARAM_FIRST_INTERVAL; i++) h.intervals[i].max = ~0u;
    h.rmask = ~0u; h.info = ~0u;
    hw_mask(&h, SNDRV_PCM_HW_PARAM_ACCESS, SNDRV_PCM_ACCESS_RW_INTERLEAVED);
    hw_mask(&h, SNDRV_PCM_HW_PARAM_FORMAT, SNDRV_PCM_FORMAT_S16_LE);
    hw_mask(&h, SNDRV_PCM_HW_PARAM_SUBFORMAT, SNDRV_PCM_SUBFORMAT_STD);
    hw_so(&h, SNDRV_PCM_HW_PARAM_CHANNELS, 2);
    hw_so(&h, SNDRV_PCM_HW_PARAM_RATE, TAXA);
    hw_so(&h, SNDRV_PCM_HW_PARAM_PERIOD_SIZE, PERIODO);
    hw_so(&h, SNDRV_PCM_HW_PARAM_BUFFER_SIZE, BUFFER_HW);
    if (ioctl(f, SNDRV_PCM_IOCTL_HW_PARAMS, &h) < 0) { perror("HW_PARAMS"); close(f); return -1; }
    struct snd_pcm_sw_params s; memset(&s, 0, sizeof s);
    s.tstamp_mode = SNDRV_PCM_TSTAMP_NONE; s.period_step = 1; s.avail_min = PERIODO;
    s.start_threshold = ALVO_HW; s.stop_threshold = BUFFER_HW; s.boundary = BUFFER_HW;
    while (s.boundary * 2 <= 0x7fffffffUL - BUFFER_HW) s.boundary *= 2;
    if (ioctl(f, SNDRV_PCM_IOCTL_SW_PARAMS, &s) < 0) { perror("SW_PARAMS"); close(f); return -1; }
    if (ioctl(f, SNDRV_PCM_IOCTL_PREPARE) < 0) { perror("PREPARE"); close(f); return -1; }
    return f;
}
#endif

static const int16_t *quadro(struct voz *v, uint32_t seq) {
    static int16_t tmp[QUADRO];
    int i = seq % ANEL;
    if (v->tem[i] && v->dono[i] == seq) {
        memcpy(v->anterior, v->anel[i], sizeof v->anterior);
        if (v->buracos) for (int k = 0; k < 48; k++) v->anterior[k] = (int16_t)(v->anterior[k] * k / 48);
        v->buracos = 0;
        return v->anterior;
    }
    v->buracos++;
    for (int k = 0; k < QUADRO; k++) {
        float g = v->buracos == 1 ? 0.7f * (1.0f - (float)k / QUADRO) : 0.0f;
        tmp[k] = (int16_t)(v->anterior[QUADRO - 1 - k] * g);
    }
    return tmp;
}

/* Encurta a fila sem clique: acha onde a onda se repete e emenda os dois pontos. Devolve quantas amostras pulou. */
static int emenda(const struct voz *v, uint32_t seq, int16_t *fora) {
    static int16_t x[QUADRO * 4];
    for (int f = 0; f < 4; f++) {
        int i = (seq + f) % ANEL;
        if (!v->tem[i] || v->dono[i] != seq + f) return 0;
        memcpy(x + f * QUADRO, v->anel[i], sizeof v->anel[i]);
    }
    int melhor = QUADRO; float nota = -1e30f;
    for (int l = 96; l <= 2 * QUADRO; l += 2) {
        float c = 0, e = 1;
        for (int k = 0; k < QUADRO; k += 2) { c += (float)x[k] * x[l + k]; e += (float)x[l + k] * x[l + k]; }
        c = c > 0 ? c * c / e : -1;
        if (c > nota) { nota = c; melhor = l; }
    }
    for (int k = 0; k < QUADRO; k++) {
        float g = (float)k / QUADRO;
        fora[k] = (int16_t)(x[k] * (1 - g) + x[melhor + k] * g);
    }
    return melhor;
}

static void soma_voz(struct voz *v, float *mistura) {
    if (v->ger != v->geracao) {
        v->ger = v->geracao; v->prox = v->base_seq; v->pos = QUADRO; v->frac = 0;
        memset(v->hist, 0, sizeof v->hist); memset(v->anterior, 0, sizeof v->anterior);
        v->buracos = 0; v->enchendo = 1; v->resto = 0; v->media = 0; v->ult_emenda = 0;
    }
    float alvo = v->pico_ms + 14;
    if (alvo < 20) alvo = 20; else if (alvo > 35) alvo = 35;
    float fila = ((float)(int32_t)(v->ultimo_seq + 1 - v->prox) * QUADRO + (QUADRO - v->pos)) / (TAXA / 1000.0f);
    if (fila > alvo + 200 || fila < -5) {
        v->prox = v->ultimo_seq + 1 - (uint32_t)(alvo / 5); v->pos = QUADRO; v->media = fila = alvo;
    }
    if (v->enchendo && fila >= alvo) {
        /* Depois de um soluço chega tudo de uma vez; como já está em silêncio, pula direto pro mais novo. */
        if (fila > alvo + 10) { int q = (int)(alvo / 5) + 1; v->prox = v->ultimo_seq + 1 - (uint32_t)q; v->pos = QUADRO; fila = q * 5.0f; }
        v->enchendo = 0; v->media = fila;
    }
    v->media += (fila - v->media) * 0.02f;
    float dif = (v->media - alvo) * 0.0005f;
    if (dif > 0.005f) dif = 0.005f; else if (dif < -0.005f) dif = -0.005f;
    double passo = 1.0 + dif;
    for (int i = 0; i < PERIODO; i++) {
        while (v->frac >= 1.0) {
            if (v->pos >= QUADRO) {
                int acabou = (int32_t)(v->ultimo_seq - v->prox) < 0;
                if (!v->enchendo && acabou) { v->enchendo = 1; if (agora_ms() - v->ultimo_ms < 300) v->faltas++; }
                int pulou = 0;
                if (!v->enchendo && fila > alvo + 12 && agora_ms() - v->ult_emenda >= 30 && (pulou = emenda(v, v->prox, v->bloco))) {
                    v->ult_emenda = agora_ms(); v->emendas++; fila -= pulou / 48.0f; v->media = fila;
                    v->resto = pulou % QUADRO; v->prox += (uint32_t)(pulou + QUADRO) / QUADRO; v->pos = 0;
                } else {
                    memcpy(v->bloco, quadro(v, v->enchendo ? v->prox - ANEL : v->prox), sizeof v->bloco);
                    if (!v->enchendo) v->prox++;
                    v->pos = v->resto; v->resto = 0;
                }
            }
            v->hist[0] = v->hist[1]; v->hist[1] = v->hist[2]; v->hist[2] = v->hist[3]; v->hist[3] = v->bloco[v->pos++];
            v->frac -= 1.0;
        }
        float t = (float)v->frac, a = v->hist[0], b = v->hist[1], c = v->hist[2], d = v->hist[3];
        mistura[i] += b + 0.5f * t * (c - a + t * (2*a - 5*b + 4*c - d + t * (3*(b - c) + d - a)));
        v->frac += passo;
    }
    if (v->enchendo) v->pos = QUADRO;
    v->fila_ms = v->media;
}

/* Até 70% passa intacto; dali pra cima curva suave, pra duas vozes fortes não estourarem. */
static int16_t limita(float x, int varias) {
    float a = fabsf(x);
    if (varias && a > 22937) { a = 22937 + 9830 * (1 - 1 / (1 + (a - 22937) / 9830)); x = x < 0 ? -a : a; }
    return x > 32767 ? 32767 : x < -32768 ? -32768 : (int16_t)x;
}

#ifdef JORDYMIC_APP
static void *toca(void *x);
#else
static void *toca(void *x) {
    (void)x;
    struct sched_param sp = { .sched_priority = 20 };
    if (pthread_setschedparam(pthread_self(), SCHED_FIFO, &sp)) fprintf(stderr, "sem prioridade de tempo real\n");
    int f = -1;
    float mistura[PERIODO]; int16_t saida[PERIODO * 2];

    for (;;) {
        pthread_mutex_lock(&trava);
        while (!no_ar()) {
            if (f >= 0) { close(f); f = -1; }
            pthread_cond_wait(&acorda, &trava);
        }
        pthread_mutex_unlock(&trava);

        if (f < 0) {
            f = abre_pcm();
            pthread_mutex_lock(&trava); ocupada = f < 0; pthread_mutex_unlock(&trava);
            if (f < 0) { usleep(200000); continue; }
        }

        snd_pcm_sframes_t atraso = 0;
        if (ioctl(f, SNDRV_PCM_IOCTL_DELAY, &atraso) < 0) {
            if (errno == ENODEV) { close(f); f = -1; continue; }
            estouros++; ioctl(f, SNDRV_PCM_IOCTL_PREPARE); atraso = 0;
        }
        /* Com menos de 25 ms aqui, ou blocos menores que o PERIODO, a TV engasga calada: toca 93 a 95% e a fila cresce. */
        if (atraso >= ALVO_HW) { usleep(1000); continue; }

        memset(mistura, 0, sizeof mistura);
        pthread_mutex_lock(&trava);
        int varias = no_ar() > 1;
        for (int i = 0; i < N_VOZES; i++) if (vozes[i].ativa) soma_voz(&vozes[i], mistura);
        saida_ms = (float)(atraso + PERIODO) / (TAXA / 1000.0f);
        pthread_mutex_unlock(&trava);
        for (int i = 0; i < PERIODO; i++) saida[i*2] = saida[i*2+1] = limita(mistura[i], varias);

        struct snd_xferi xf = { .buf = saida, .frames = PERIODO };
        if (ioctl(f, SNDRV_PCM_IOCTL_WRITEI_FRAMES, &xf) < 0) {
            if (errno == EPIPE || errno == ESTRPIPE || errno == EBADFD) { estouros++; ioctl(f, SNDRV_PCM_IOCTL_PREPARE); }
            else if (errno != EAGAIN) { perror("WRITEI"); close(f); f = -1; }
            usleep(1000);
        }
    }
    return NULL;
}
#endif

/* ---------- rede ---------- */

static void recusa(const struct sockaddr_in *de, uint8_t motivo) { envia(de, RECUSADO, &motivo, 1); }

static void encerra(struct voz *v, const char *porque) {
    pthread_mutex_lock(&trava);
    if (v->ativa) {
        v->ativa = 0;
        printf("sessao encerrada de %s (%s): %u recebidos, %u perdidos, %u faltas, %u emendas, %u estouros, maior vao %u ms\n",
               inet_ntoa(v->de.sin_addr), porque, v->recebidos, v->perdidos, v->faltas, v->emendas, estouros, v->maior_vao);
    }
    pthread_mutex_unlock(&trava);
}

static struct voz *dono_do_pacote(const uint8_t *b, size_t n, const struct sockaddr_in *de) {
    uint8_t m[32];
    for (int volta = 0; volta < 2; volta++)
        for (int i = 0; i < N_VOZES; i++) {
            struct voz *v = &vozes[i];
            int mesmo = v->de.sin_addr.s_addr == de->sin_addr.s_addr && v->de.sin_port == de->sin_port;
            if (!v->ativa || mesmo == volta) continue;
            hmac256(v->chave, 32, b, n - 8, NULL, 0, m);
            if (mac_igual(m, b + n - 8, 8)) return v;
        }
    return NULL;
}

static struct voz *comeca(const uint8_t *b, size_t n, const struct sockaddr_in *de) {
    uint8_t m[32]; int p = 0;
    for (; p < MAX_CHAVES; p++) {
        if (!pend[p].ativo) continue;
        hmac256(pend[p].chave, 32, b, n - 8, NULL, 0, m);
        if (mac_igual(m, b + n - 8, 8)) break;
    }
    if (p == MAX_CHAVES) return NULL;
    struct voz *v = NULL;
    for (int i = 0; i < N_VOZES; i++) if (vozes[i].ativa && !memcmp(vozes[i].id, pend[p].id, 4)) v = &vozes[i];
    for (int i = 0; i < N_VOZES && !v; i++) if (!vozes[i].ativa) v = &vozes[i];
    if (!v) return NULL;
    uint32_t seq = g32(b + 6);
    pthread_mutex_lock(&trava);
    memcpy(v->chave, pend[p].chave, 32); memcpy(v->id, pend[p].id, 4); memset(v->tem, 0, sizeof v->tem);
    v->ativa = 1; v->geracao++; v->base_seq = seq - 2; v->ultimo_seq = seq - 1; v->de = *de;
    v->perdidos = v->recebidos = v->faltas = v->emendas = v->maior_vao = 0;
    v->ultimo_ms = agora_ms(); v->fila_ms = 0; v->pico_ms = 6;
    pend[p].ativo = 0;
    int n_ar = no_ar();
    pthread_cond_signal(&acorda);
    pthread_mutex_unlock(&trava);
    printf("sessao nova de %s, %d no ar\n", inet_ntoa(de->sin_addr), n_ar);
    return v;
}

static void trata_audio(const uint8_t *b, size_t n, const struct sockaddr_in *de) {
    if (n != 6 + 8 + QUADRO * 2 + 8) return;
    struct voz *v = dono_do_pacote(b, n, de);
    if (!v && !(v = comeca(b, n, de))) return;
    uint32_t seq = g32(b + 6), ts = g32(b + 10);
    pthread_mutex_lock(&trava);
    int32_t d = (int32_t)(seq - v->ultimo_seq); int i = seq % ANEL;
    if (d > -ANEL && d < 4000 && !(v->tem[i] && v->dono[i] == seq)) {
        for (int k = 0; k < QUADRO; k++) v->anel[i][k] = (int16_t)(b[14 + k*2] | b[15 + k*2] << 8);
        v->dono[i] = seq; v->tem[i] = 1; v->recebidos++;
        if (d > 0) {
            uint64_t t = agora_ms(); uint32_t espera = (uint32_t)(t - v->ultimo_ms); float vao = (float)espera - 5;
            v->perdidos += d - 1; v->ultimo_seq = seq; v->ts = ts;
            v->pico_ms *= 0.9996f;
            if (vao > v->pico_ms && vao < 40) v->pico_ms += (vao - v->pico_ms) * 0.6f;
            if (espera > v->maior_vao) v->maior_vao = espera;
            v->ultimo_ms = t; v->de = *de;
        } else if (v->perdidos) v->perdidos--;
    }
    pthread_mutex_unlock(&trava);
}

static void manda_estado(struct voz *v) {
    uint8_t b[6 + 21 + 8] = {'J','M','I','C',1,ESTADO}, m[32]; struct sockaddr_in de;
    pthread_mutex_lock(&trava);
    p32(b + 6, v->ts); p16(b + 10, (uint32_t)(agora_ms() - v->ultimo_ms));
    p16(b + 12, v->fila_ms > 0 ? (uint32_t)(v->fila_ms * 10) : 0); p16(b + 14, (uint32_t)(saida_ms * 10));
    p32(b + 16, v->perdidos); p32(b + 20, v->recebidos); b[24] = (uint8_t)ocupada; b[25] = b[26] = 0;
    hmac256(v->chave, 32, b, 27, NULL, 0, m); de = v->de;
    pthread_mutex_unlock(&trava);
    memcpy(b + 27, m, 8);
    sendto(sock, b, sizeof b, 0, (struct sockaddr *)&de, sizeof de);
}

static void trata(const uint8_t *b, size_t n, const struct sockaddr_in *de) {
    if (n < 6 || memcmp(b, "JMIC", 4) || b[4] != 1) return;
    const uint8_t *d = b + 6; size_t l = n - 6; uint8_t m[32], r[32];
    switch (b[5]) {
    case PROCURA: envia(de, AQUI, nome, 32); break;
    case PAREAR:
        if (l != 16) break;
        if (par.ativo && !memcmp(par.nP, d, 16)) { envia(de, DESAFIO_PAR, par.nT, 16); break; }
        if (par.criado && agora_ms() - par.criado < 8000) { recusa(de, 4); break; }
        memcpy(par.nP, d, 16); aleatorio(par.nT, 16);
        { uint32_t v; do aleatorio(&v, 4); while (v >= 4294000000u); snprintf(par.codigo, 7, "%06u", v % 1000000); }
        par.ativo = 1; par.tentativas = 0; par.criado = par.mostrado = agora_ms(); par.de = *de;
        mostra_codigo(par.codigo); envia(de, DESAFIO_PAR, par.nT, 16);
        printf("pareamento pedido por %s\n", inet_ntoa(de->sin_addr));
        break;
    case PROVA:
        if (l != 32) break;
        if (!par.ativo || agora_ms() - par.criado > 120000) { par.ativo = 0; recusa(de, 2); break; }
        if (par.de.sin_addr.s_addr != de->sin_addr.s_addr) break;
        deriva((uint8_t *)par.codigo, 6, "fone", par.nP, par.nT, m);
        if (!mac_igual(m, d, 32)) {
            if (++par.tentativas >= 5) { par.ativo = 0; recusa(de, 2); } else recusa(de, 1);
            break;
        }
        deriva((uint8_t *)par.codigo, 6, "chave", par.nP, par.nT, m);
        grava_chave(m); par.ativo = 0; memset(par.codigo, 0, 7);
        hmac256(m, 32, "ok", 2, NULL, 0, r); envia(de, PAREADO, r, 32);
        printf("pareado com %s\n", inet_ntoa(de->sin_addr));
        break;
    case OLA:
        if (l != 20) break;
        for (int i = n_chaves - 1; i >= 0; i--) {
            hmac256(chaves[i], 32, "id", 2, NULL, 0, m);
            if (memcmp(m, d, 4)) continue;
            if (!pend[i].ativo || memcmp(pend[i].nP, d + 4, 16)) {
                memcpy(pend[i].nP, d + 4, 16); memcpy(pend[i].id, m, 4); aleatorio(pend[i].nT, 16);
                deriva(chaves[i], 32, "sessao", pend[i].nP, pend[i].nT, pend[i].chave); pend[i].ativo = 1;
            }
            uint8_t c[32]; memcpy(c, pend[i].nP, 16); memcpy(c + 16, pend[i].nT, 16);
            envia(de, DESAFIO, c, 32);
            return;
        }
        recusa(de, 3);
        break;
    case AUDIO: trata_audio(b, n, de); break;
    case FIM:
        if (l != 12) break;
        { struct voz *v = dono_do_pacote(b, n, de); if (v && (int32_t)(g32(d) - v->ultimo_seq) >= 0) encerra(v, "celular desligou"); }
        break;
    }
}

static int escuta(void) {
    sock = socket(AF_INET, SOCK_DGRAM | SOCK_CLOEXEC, 0);
    int rb = 131072; setsockopt(sock, SOL_SOCKET, SO_RCVBUF, &rb, sizeof rb);
    int tos = 0xC0; setsockopt(sock, IPPROTO_IP, IP_TOS, &tos, sizeof tos);
    struct sockaddr_in eu = { .sin_family = AF_INET, .sin_port = htons(PORTA) };
    if (bind(sock, (struct sockaddr *)&eu, sizeof eu)) { perror("bind"); return 0; }
    return 1;
}

static void atende(void) {
    uint64_t ult_estado = 0;
    while (!parar) {
        struct pollfd p = { .fd = sock, .events = POLLIN };
        if (poll(&p, 1, no_ar() ? 100 : par.ativo ? 500 : OCIOSO) > 0) {
            uint8_t b[1024]; struct sockaddr_in de; socklen_t dl = sizeof de;
            ssize_t n = recvfrom(sock, b, sizeof b, 0, (struct sockaddr *)&de, &dl);
            if (n > 0) trata(b, (size_t)n, &de);
        }
        if (par.ativo) {
            uint64_t t = agora_ms();
            if (t - par.criado > 120000) par.ativo = 0;
            else if (t - par.mostrado > 5000) { par.mostrado = t; mostra_codigo(par.codigo); }
        }
        uint64_t t = agora_ms(); int manda = t - ult_estado >= 300;
        if (manda) ult_estado = t;
        for (int i = 0; i < N_VOZES; i++) {
            if (!vozes[i].ativa) continue;
            if (t - vozes[i].ultimo_ms > 2000) encerra(&vozes[i], "sem sinal");
            else if (manda) manda_estado(&vozes[i]);
        }
    }
}

#ifndef JORDYMIC_APP
int main(int argc, char **argv) {
    setvbuf(stdout, NULL, _IOLBF, 0);
    if (argc > 1) snprintf(nome, sizeof nome, "%s", argv[1]);
    if (argc > 2) dispositivo = argv[2];
    signal(SIGCHLD, SIG_IGN); signal(SIGPIPE, SIG_IGN); signal(SIGHUP, SIG_IGN);
    mlockall(MCL_CURRENT);
    le_chaves();
    if (!escuta()) return 1;
    pthread_t th; pthread_attr_t at; pthread_attr_init(&at); pthread_attr_setstacksize(&at, 131072);
    pthread_create(&th, &at, toca, NULL);
    printf("jordymicd pronto na porta %d, %d celular(es) pareado(s)\n", PORTA, n_chaves);
    atende();
    return 0;
}
#endif
