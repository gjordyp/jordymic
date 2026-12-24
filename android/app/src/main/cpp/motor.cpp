#include <android/log.h>
#include <arpa/inet.h>
#include <jni.h>
#include <oboe/Oboe.h>
#include <poll.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>
#include <memory>
#include <mutex>
#include <thread>
#include "dsp.h"
#include "medidor.h"
#include "sha256.h"

#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, "JordyMic", __VA_ARGS__)

namespace {

constexpr int TAXA = 48000, QUADRO = 240;

uint32_t agoraMs() {
    timespec t{}; clock_gettime(CLOCK_MONOTONIC, &t);
    return (uint32_t)((uint64_t)t.tv_sec * 1000 + t.tv_nsec / 1000000);
}
void p32(uint8_t *p, uint32_t v) { for (int i = 0; i < 4; i++) p[i] = (uint8_t)(v >> 8 * i); }
uint32_t g32(const uint8_t *p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }
uint32_t g16(const uint8_t *p) { return p[0] | p[1] << 8; }

class EnvioTv {
    int sock = -1; sockaddr_in para{}; uint8_t chave[32]{}; uint32_t seq = 0;
    int16_t quadro[QUADRO]{}; int cheio = 0;
    std::thread ouvinte; std::atomic<bool> vivo{false};

    void ouve() {
        while (vivo) {
            pollfd p{sock, POLLIN, 0};
            if (poll(&p, 1, 200) <= 0) continue;
            uint8_t b[64], m[32]; ssize_t n = recv(sock, b, sizeof b, 0);
            if (n != 35 || memcmp(b, "JMIC", 4) || b[5] != 11) continue;
            hmac256(chave, 32, b, 27, nullptr, 0, m);
            if (!mac_igual(m, b + 27, 8)) continue;
            uint32_t t = agoraMs(); float r = (float)(int32_t)(t - g32(b + 6) - g16(b + 10));
            if (r >= 0 && r < 2000) rede = rede < 0 ? r : rede + (r - rede) * 0.3f;
            fila = g16(b + 12) / 10.0f; saida = g16(b + 14) / 10.0f;
            perdidos = g32(b + 16); recebidos = g32(b + 20); ocupada = b[24] & 1; ultimo = t;
        }
    }
public:
    std::atomic<float> rede{-1}, fila{0}, saida{0};
    std::atomic<uint32_t> perdidos{0}, recebidos{0}, ultimo{0}; std::atomic<bool> ocupada{false};

    bool abre(const char *ip, int porta, const uint8_t k[32]) {
        para.sin_family = AF_INET; para.sin_port = htons(porta); memcpy(chave, k, 32);
        if (inet_pton(AF_INET, ip, &para.sin_addr) != 1) return false;
        sock = socket(AF_INET, SOCK_DGRAM | SOCK_NONBLOCK | SOCK_CLOEXEC, 0);
        if (sock < 0) return false;
        int tos = 0xC0; setsockopt(sock, IPPROTO_IP, IP_TOS, &tos, sizeof tos);
        connect(sock, (sockaddr *)&para, sizeof para);
        ultimo = agoraMs(); vivo = true; ouvinte = std::thread([this] { ouve(); });
        return true;
    }
    void amostras(const float *x, int n) {
        for (int i = 0; i < n; i++) {
            quadro[cheio++] = (int16_t)(std::clamp(x[i], -1.0f, 1.0f) * 32767);
            if (cheio < QUADRO) continue;
            cheio = 0;
            uint8_t b[14 + QUADRO * 2 + 8] = {'J','M','I','C',1,10}, m[32];
            p32(b + 6, ++seq); p32(b + 10, agoraMs()); memcpy(b + 14, quadro, sizeof quadro);
            hmac256(chave, 32, b, sizeof b - 8, nullptr, 0, m); memcpy(b + sizeof b - 8, m, 8);
            send(sock, b, sizeof b, MSG_DONTWAIT);
        }
    }
    ~EnvioTv() {
        if (sock < 0) return;
        vivo = false; if (ouvinte.joinable()) ouvinte.join();
        uint8_t b[18] = {'J','M','I','C',1,12}, m[32]; p32(b + 6, ++seq);
        hmac256(chave, 32, b, 10, nullptr, 0, m); memcpy(b + 10, m, 8);
        for (int i = 0; i < 3; i++) send(sock, b, 18, 0);
        close(sock);
    }
};

class Anel {
    static constexpr uint32_t T = 16384; float d[T]{}; std::atomic<uint32_t> w{0}, r{0};
public:
    int tem() const { return (int)(w.load(std::memory_order_acquire) - r.load(std::memory_order_acquire)); }
    void poe(const float *x, int n) {
        uint32_t i = w.load(std::memory_order_relaxed);
        if (tem() + n > (int)T) return;
        for (int k = 0; k < n; k++) d[(i + k) % T] = x[k];
        w.store(i + n, std::memory_order_release);
    }
    void tira(float *x, int n) {
        uint32_t i = r.load(std::memory_order_relaxed); int h = std::min(n, tem());
        for (int k = 0; k < h; k++) x[k] = d[(i + k) % T];
        for (int k = h; k < n; k++) x[k] = 0;
        r.store(i + h, std::memory_order_release);
    }
    void pula(int n) { r.fetch_add((uint32_t)std::min(n, tem()), std::memory_order_release); }
};

class Motor : public oboe::AudioStreamDataCallback, public oboe::AudioStreamErrorCallback {
    std::shared_ptr<oboe::AudioStream> mic, alto; std::unique_ptr<EnvioTv> tv;
    std::unique_ptr<oboe::LatencyTuner> fila; Medidor medidor;
    std::mutex trava, travaTv; Anel anel; float tmp[4096]{}; bool local = false, rapido = false; int sobra = 0, voltas = 0, folga = 1 << 20;
public:
    Voz voz; std::atomic<int> erro{0};

    oboe::DataCallbackResult onAudioReady(oboe::AudioStream *s, void *dados, int32_t n) override {
        auto *f = (float *)dados;
        if (s->getDirection() == oboe::Direction::Output) {
            int canais = s->getChannelCount();
            if (fila) fila->tune();
            int limite = std::max(n, s->getFramesPerBurst()) + TAXA / 100;
            if (rapido) {
                folga = std::min(folga, anel.tem() - n);
                if (++voltas >= 50) { if (folga > 288) anel.pula(folga - 144); folga = 1 << 20; voltas = 0; }
            } else if (anel.tem() > limite + TAXA / 100) { if (++sobra > 20) { anel.pula(anel.tem() - limite); sobra = 0; } } else sobra = 0;
            while (n > 0) {
                int k = std::min(n, 4096); static thread_local float m[4096];
                anel.tira(m, k);
                for (int i = 0; i < k; i++) for (int c = 0; c < canais; c++) *f++ = m[i];
                n -= k;
            }
            return oboe::DataCallbackResult::Continue;
        }
        while (n > 0) {
            int k = std::min(n, 4096); memcpy(tmp, f, k * sizeof(float));
            voz.processa(tmp, k);
            if (medidor.fase.load(std::memory_order_acquire) == Medidor::MEDINDO) medidor.passa(f, tmp, k);
            if (local) anel.poe(tmp, k);
            else if (travaTv.try_lock()) { if (tv) tv->amostras(tmp, k); travaTv.unlock(); }
            f += k; n -= k;
        }
        return oboe::DataCallbackResult::Continue;
    }
    void onErrorAfterClose(oboe::AudioStream *, oboe::Result r) override { LOGI("fluxo caiu: %s", oboe::convertToText(r)); erro = 1; }

    int liga(bool saidaLocal, int idMic, int idSaida, bool chamada) {
        std::lock_guard<std::mutex> l(trava); fecha(); erro = 0; local = saidaLocal; rapido = chamada; voltas = 0; folga = 1 << 20; anel.pula(1 << 20);
        voz.prepara(TAXA);
        oboe::AudioStreamBuilder b;
        b.setDirection(oboe::Direction::Input)->setPerformanceMode(oboe::PerformanceMode::LowLatency)
            ->setSharingMode(oboe::SharingMode::Exclusive)->setFormat(oboe::AudioFormat::Float)->setFormatConversionAllowed(true)
            ->setChannelCount(1)->setSampleRate(TAXA)->setSampleRateConversionQuality(oboe::SampleRateConversionQuality::Fastest)
            ->setInputPreset(oboe::InputPreset::VoicePerformance)->setDataCallback(this)->setErrorCallback(this);
        if (idMic > 0) b.setDeviceId(idMic);
        auto r = b.openStream(mic);
        if (r != oboe::Result::OK) { LOGI("microfone: %s", oboe::convertToText(r)); return 1; }
        if (local) {
            oboe::AudioStreamBuilder o;
            o.setDirection(oboe::Direction::Output)->setPerformanceMode(oboe::PerformanceMode::LowLatency)
                ->setSharingMode(oboe::SharingMode::Shared)->setFormat(oboe::AudioFormat::Float)->setFormatConversionAllowed(true)
                ->setChannelCount(2)->setSampleRate(TAXA)->setSampleRateConversionQuality(oboe::SampleRateConversionQuality::Fastest)
                ->setUsage(chamada ? oboe::Usage::VoiceCommunication : oboe::Usage::Media)
                ->setContentType(chamada ? oboe::ContentType::Speech : oboe::ContentType::Music)->setDataCallback(this)->setErrorCallback(this);
            if (idSaida > 0) o.setDeviceId(idSaida);
            r = o.openStream(alto);
            if (r != oboe::Result::OK) { LOGI("saida: %s", oboe::convertToText(r)); fecha(); return 2; }
            int burst = alto->getFramesPerBurst();
            alto->setBufferSizeInFrames(chamada ? burst : burst * 2);
            if (chamada) { fila = std::make_unique<oboe::LatencyTuner>(*alto, burst * 2); fila->setMinimumBufferSize(burst); }
            if (alto->requestStart() != oboe::Result::OK) { fecha(); return 2; }
            LOGI("saida: chamada=%d aparelho=%d pedido=%d burst=%d fila=%d", chamada, alto->getDeviceId(), idSaida, alto->getFramesPerBurst(), alto->getBufferSizeInFrames());
        }
        if (mic->requestStart() != oboe::Result::OK) { fecha(); return 1; }
        LOGI("microfone: aparelho=%d pedido=%d", mic->getDeviceId(), idMic);
        LOGI("ligado: api=%s taxa=%d burst=%d exclusivo=%d baixa=%d", oboe::convertToText(mic->getAudioApi()), mic->getSampleRate(),
             mic->getFramesPerBurst(), mic->getSharingMode() == oboe::SharingMode::Exclusive, mic->getPerformanceMode() == oboe::PerformanceMode::LowLatency);
        return 0;
    }
    bool sessaoTv(const char *ip, int porta, const uint8_t k[32]) {
        auto novo = std::make_unique<EnvioTv>();
        if (!novo->abre(ip, porta, k)) return false;
        { std::lock_guard<std::mutex> l(travaTv); std::swap(tv, novo); }
        return true;
    }
    void fecha() {
        if (mic) { mic->stop(); mic->close(); mic.reset(); }
        if (alto) { alto->stop(); alto->close(); alto.reset(); }
        std::unique_ptr<EnvioTv> v; { std::lock_guard<std::mutex> l(travaTv); std::swap(v, tv); }
        fila.reset(); medidor.fase = Medidor::PARADO; voz.nivel = 0;
    }
    void desliga() { std::lock_guard<std::mutex> l(trava); fecha(); }

    float mede() {
        {
            std::lock_guard<std::mutex> l(trava);
            if (!mic) return Medidor::INTERROMPIDO;
            medidor.comeca();
        }
        for (int i = 0; i < 160 && medidor.fase == Medidor::MEDINDO; i++) usleep(50000);
        std::lock_guard<std::mutex> l(trava);
        if (medidor.fase != Medidor::PRONTO) { fechaMedida(); return Medidor::INTERROMPIDO; }
        float ms = medidor.resultado(); fechaMedida();
        LOGI("medido: %.1f ms, chamada=%d local=%d fila=%d falhas=%d", ms, rapido, local, alto ? alto->getBufferSizeInFrames() : 0, alto ? alto->getXRunCount().value() : 0);
        return ms;
    }
    void fechaMedida() { medidor.fase = Medidor::PARADO; }

    void estado(float *e) {
        std::lock_guard<std::mutex> l(trava);
        e[0] = voz.nivel; e[1] = (float)voz.cortes(); e[2] = (float)erro.load(); e[3] = -1;
        if (mic) { auto x = mic->calculateLatencyMillis(); e[3] = x ? (float)x.value() : mic->getFramesPerBurst() * 1000.0f / TAXA; }
        e[4] = e[5] = e[6] = -1; e[7] = e[8] = 0; e[9] = -1; e[10] = 0; e[11] = -1;
        std::lock_guard<std::mutex> t(travaTv);
        if (tv) {
            e[4] = tv->rede; e[5] = tv->fila; e[6] = tv->saida; e[7] = (float)tv->perdidos.load(); e[8] = (float)tv->recebidos.load();
            e[9] = (float)(agoraMs() - tv->ultimo.load()); e[10] = tv->ocupada;
        }
        if (alto) { auto x = alto->calculateLatencyMillis(); e[11] = (x ? (float)x.value() : -1); if (e[11] >= 0) e[11] += anel.tem() * 1000.0f / TAXA; }
    }
};

Motor motor;
}

#define JNI(r, n) extern "C" JNIEXPORT r JNICALL Java_com_gabriel_jordymic_Motor_##n
JNI(jint, liga)(JNIEnv *, jobject, jboolean local, jint mic, jint saida, jboolean chamada) { return motor.liga(local, mic, saida, chamada); }
JNI(void, desliga)(JNIEnv *, jobject) { motor.desliga(); }
JNI(jboolean, sessaoTv)(JNIEnv *e, jobject, jstring ip, jint porta, jbyteArray k) {
    if (e->GetArrayLength(k) != 32) return false;
    uint8_t c[32]; e->GetByteArrayRegion(k, 0, 32, (jbyte *)c);
    const char *s = e->GetStringUTFChars(ip, nullptr); bool r = motor.sessaoTv(s, porta, c);
    e->ReleaseStringUTFChars(ip, s); memset(c, 0, 32); return r;
}
JNI(void, ajusta)(JNIEnv *, jobject, jfloat ganho, jboolean anti, jboolean porta, jboolean mudo) {
    motor.voz.ganho = ganho; motor.voz.antiLigado = anti; motor.voz.portaLigada = porta; motor.voz.mudo = mudo;
}
JNI(jfloat, mede)(JNIEnv *, jobject) { return motor.mede(); }
JNI(jfloatArray, estado)(JNIEnv *e, jobject) {
    float v[12]; motor.estado(v); auto a = e->NewFloatArray(12); e->SetFloatArrayRegion(a, 0, 12, v); return a;
}
