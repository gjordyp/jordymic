#pragma once
#include <algorithm>
#include <atomic>
#include <cmath>
#include <vector>

// Troca a voz por bipes e procura cada bipe no próprio microfone. A distância em amostras é o caminho inteiro da voz.
class Medidor {
    static constexpr int TAXA = 48000, REDUZ = 3, BIPES = 4, INICIO = TAXA / 4, PASSO = TAXA * 11 / 10, DURACAO = TAXA * 12 / 100;
    static constexpr int TOTAL = INICIO + BIPES * PASSO + DURACAO, BUSCA = TAXA / REDUZ;
    std::vector<float> bipe, ouvido; int pos = 0;
public:
    enum { PARADO, MEDINDO, PRONTO };
    static constexpr float NAO_OUVIU = -1, INTERROMPIDO = -2;
    std::atomic<int> fase{PARADO};

    void comeca() {
        bipe.resize(DURACAO); ouvido.assign(TOTAL, 0); pos = 0;
        double f = 0;
        for (int i = 0; i < DURACAO; i++) {
            double t = (double)i / DURACAO, borda = std::min(1.0, std::min(t, 1 - t) / 0.15);
            bipe[i] = (float)(0.35 * std::sin(f) * std::pow(std::sin(borda * M_PI / 2), 2));
            f += 2 * M_PI * (1000 + 2800 * t) / TAXA;
        }
        fase.store(MEDINDO, std::memory_order_release);
    }
    void passa(const float *entrada, float *saida, int n) {
        for (int i = 0; i < n; i++, pos++) {
            if (pos < TOTAL) ouvido[pos] = entrada[i];
            int d = pos - INICIO, k = d >= 0 ? d % PASSO : DURACAO;
            saida[i] = d >= 0 && d / PASSO < BIPES && k < DURACAO ? bipe[k] : 0;
        }
        if (pos >= TOTAL) fase.store(PRONTO, std::memory_order_release);
    }
    float resultado() const {
        auto reduz = [](const std::vector<float> &x) {
            std::vector<float> y(x.size() / REDUZ);
            for (size_t i = 0; i < y.size(); i++) y[i] = (x[i * REDUZ] + x[i * REDUZ + 1] + x[i * REDUZ + 2]) / REDUZ;
            return y;
        };
        auto b = reduz(bipe), o = reduz(ouvido); std::vector<float> achados, c(BUSCA);
        for (int q = 0; q < BIPES; q++) {
            size_t ini = (INICIO + q * PASSO) / REDUZ; float maior = 0; double soma = 0;
            for (int l = 0; l < BUSCA; l++) {
                float s = 0;
                for (size_t i = 0; i < b.size() && ini + l + i < o.size(); i++) s += b[i] * o[ini + l + i];
                c[l] = std::fabs(s); maior = std::max(maior, c[l]); soma += (double)s * s;
            }
            if (maior < 1e-7f || maior < 7 * std::sqrt(soma / BUSCA)) continue;
            int l = 0; while (c[l] < maior * 0.6f) l++;
            while (l + 1 < BUSCA && c[l + 1] > c[l]) l++;
            achados.push_back(l * 1000.0f * REDUZ / TAXA);
        }
        std::sort(achados.begin(), achados.end());
        size_t melhor = 0, quantos = 0;
        for (size_t i = 0; i < achados.size(); i++) {
            size_t j = i; while (j < achados.size() && achados[j] - achados[i] <= 15) j++;
            if (j - i > quantos) { quantos = j - i; melhor = i; }
        }
        return quantos < 2 ? NAO_OUVIU : achados[melhor + quantos / 2];
    }
};
