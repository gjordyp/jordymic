#pragma once
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstring>

struct Biquad {
    float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
    float passa(float x) {
        float y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return y;
    }
    void graves(float f, float sr) {
        float w = 2 * (float)M_PI * f / sr, c = cosf(w), a = sinf(w) / 1.4142f, n = 1 + a;
        b0 = b2 = (1 + c) / 2 / n; b1 = -(1 + c) / n; a1 = -2 * c / n; a2 = (1 - a) / n;
    }
    void agudos(float f, float sr) {
        float w = 2 * (float)M_PI * f / sr, c = cosf(w), a = sinf(w) / 1.4142f, n = 1 + a;
        b0 = b2 = (1 - c) / 2 / n; b1 = (1 - c) / n; a1 = -2 * c / n; a2 = (1 - a) / n;
    }
    void corta(float f, float q, float sr) {
        float w = 2 * (float)M_PI * f / sr, c = cosf(w), a = sinf(w) / (2 * q), n = 1 + a;
        b0 = b2 = 1 / n; b1 = a1 = -2 * c / n; a2 = (1 - a) / n;
    }
};

// Microfonia é um apito puro: um pico estreito, parado e sem harmônicos. Voz e canto têm harmônicos.
class AntiMicrofonia {
    static constexpr int N = 1024, SALTO = 512, MAX = 6;
    float sr = 48000, hist[N] = {}, re[N], im[N], janela[N];
    int pos = 0, novos = 0, ultimoBin = 0, repetido = 0;
    struct Corte { Biquad f; float freq = 0; int vida = 0; } cortes[MAX];

    void fft() {
        for (int i = 1, j = 0; i < N; i++) {
            int b = N >> 1; for (; j & b; b >>= 1) j ^= b; j ^= b;
            if (i < j) { std::swap(re[i], re[j]); std::swap(im[i], im[j]); }
        }
        for (int l = 2; l <= N; l <<= 1) {
            float a = -2 * (float)M_PI / l, wr = cosf(a), wi = sinf(a);
            for (int i = 0; i < N; i += l) {
                float cr = 1, ci = 0;
                for (int k = 0; k < l / 2; k++) {
                    int p = i + k, q = p + l / 2;
                    float tr = re[q] * cr - im[q] * ci, ti = re[q] * ci + im[q] * cr;
                    re[q] = re[p] - tr; im[q] = im[p] - ti; re[p] += tr; im[p] += ti;
                    float n = cr * wr - ci * wi; ci = cr * wi + ci * wr; cr = n;
                }
            }
        }
    }
    float pot(int k) const { return k > 0 && k < N / 2 ? re[k] * re[k] + im[k] * im[k] : 0; }
    float perto(int k) const { return std::max({pot(k - 1), pot(k), pot(k + 1)}); }

    void analisa() {
        for (int i = 0; i < N; i++) { re[i] = hist[(pos + i) % N] * janela[i]; im[i] = 0; }
        fft();
        int k0 = (int)(250 * N / sr), k1 = (int)(9000 * N / sr), m = k0; float soma = 1e-9f;
        for (int k = k0; k < k1; k++) { float p = pot(k); soma += p; if (p > pot(m)) m = k; }
        float p = pot(m), pico = perto(m) + pot(m - 2) + pot(m + 2);
        float amp = 4 * sqrtf(p) / N;
        bool apito = amp > 0.02f && (pot(m - 1) + p + pot(m + 1)) > 0.85f * soma
            && pico > 1000 * perto(2 * m) && pico > 1000 * perto(3 * m) && pico > 300 * perto(m / 2);
        if (apito && std::abs(m - ultimoBin) <= 1) repetido++; else repetido = apito ? 1 : 0;
        ultimoBin = m;
        for (auto &c : cortes) if (c.vida > 0) c.vida--;
        if (repetido < 7) return;
        repetido = 0;
        float a = logf(pot(m - 1) + 1e-12f), b = logf(p + 1e-12f), c = logf(pot(m + 1) + 1e-12f);
        float f = (m + 0.5f * (a - c) / (a - 2 * b + c - 1e-9f)) * sr / N;
        Corte *alvo = &cortes[0];
        for (auto &x : cortes) {
            if (x.vida > 0 && fabsf(x.freq - f) < 40) { alvo = &x; break; }
            if (x.vida < alvo->vida) alvo = &x;
        }
        alvo->f = Biquad(); alvo->f.corta(f, 14, sr); alvo->freq = f; alvo->vida = (int)(12 * sr / SALTO);
    }
public:
    std::atomic<int> ativos{0};
    void prepara(float taxa) {
        sr = taxa; pos = novos = repetido = 0; memset(hist, 0, sizeof hist);
        for (int i = 0; i < N; i++) janela[i] = 0.5f - 0.5f * cosf(2 * (float)M_PI * i / N);
        for (auto &c : cortes) c = Corte();
    }
    float passa(float x) {
        hist[pos] = x; pos = (pos + 1) % N;
        if (++novos >= SALTO) {
            novos = 0; analisa();
            int n = 0; for (auto &c : cortes) n += c.vida > 0; ativos = n;
        }
        for (auto &c : cortes) if (c.vida > 0) x = c.f.passa(x);
        return x;
    }
};

class Voz {
    Biquad grave1, agudo1; AntiMicrofonia anti;
    float cantor = 0, piso = 0.00075f, envGate = 0, ganhoGate = 0, ganhoAtual = 1, envLim = 0, forca = 0; bool aberto = false; int segura = 0;
    float sr = 48000;
public:
    std::atomic<float> ganho{1}, nivel{0};
    std::atomic<bool> antiLigado{true}, portaLigada{true}, mudo{false};
    void prepara(float taxa) { sr = taxa; grave1 = Biquad(); grave1.graves(120, taxa); agudo1 = Biquad(); agudo1.agudos(9000, taxa); cantor = 0; anti.prepara(taxa); envGate = ganhoGate = envLim = forca = 0; piso = 0.00075f; nivel = 0; }
    int cortes() const { return antiLigado ? anti.ativos.load() : 0; }
    void processa(float *b, int n) {
        const float g = mudo ? 0 : ganho.load(), k = 1 - expf(-1 / (0.01f * sr)), subida = 1 / (0.004f * sr), descida = 1 / (0.12f * sr), esquece = 1 - 1 / (2.5f * sr);
        const bool usaAnti = antiLigado, usaPorta = portaLigada; float pico = 0;
        for (int i = 0; i < n; i++) {
            float x = agudo1.passa(grave1.passa(b[i]));
            if (usaAnti) x = anti.passa(x);
            float a = fabsf(x);
            envGate = a > envGate ? envGate + (a - envGate) * 0.05f : envGate * (1 - 1 / (0.05f * sr));
            if (envGate < piso) piso += (envGate - piso) * 0.0005f; else piso *= 1.000004f;
            if (piso > 0.0018f) piso = 0.0018f;
            cantor = envGate > cantor ? cantor + (envGate - cantor) * 0.002f : cantor * esquece;
            const float limiar = std::max({0.003f, piso * 4, cantor * 0.16f});
            if (envGate > limiar) { aberto = true; segura = (int)(0.12f * sr); }
            else if (envGate < limiar * 0.5f && --segura <= 0) { aberto = false; segura = 0; }
            float alvo = !usaPorta || aberto ? 1.0f : 0.0f;
            ganhoGate += (alvo - ganhoGate) * (alvo > ganhoGate ? 1 / (0.002f * sr) : 1 / (0.06f * sr));
            ganhoAtual += (g - ganhoAtual) * k;
            const float x2 = x * x;
            forca += (x2 - forca) * (x2 > forca ? subida : descida);
            const float media = sqrtf(forca);
            x *= ganhoGate * ganhoAtual * (media > 0.08f ? powf(0.08f / media, 0.667f) : 1.0f);
            a = fabsf(x);
            envLim = a > envLim ? envLim + (a - envLim) * 0.03f : envLim * (1 - 1 / (0.08f * sr));
            if (envLim > 0.85f) x *= 0.85f / envLim;
            if (fabsf(x) > 0.8f) x = copysignf(0.8f + 0.19f * tanhf((fabsf(x) - 0.8f) / 0.19f), x);
            pico = std::max(pico, fabsf(x)); b[i] = x;
        }
        float ant = nivel; nivel = pico > ant ? pico : ant * 0.93f;
    }
};
