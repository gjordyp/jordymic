# JordyMic na Google TV

Receptor do JordyMic pra TV com Google TV ou Android TV. A voz do celular chega pelo Wi-Fi e toca **por cima do YouTube**. Não precisa de root: é um app comum, instalado na TV.

O app do celular é o mesmo usado na TV LG, sem nenhuma mudança.

## A TV onde foi feito e testado

| | |
|---|---|
| Marca | TCL |
| Nome que ela mostra | `Smart TV Pro` (é um nome genérico; o modelo de verdade está na etiqueta atrás da TV) |
| Placa | `BeyondTV4`, Realtek `RTD2851M` |
| Sistema | Google TV com Android 11 (API 30), correção de segurança de março de 2024 |
| Processador | ARM Cortex-A55 de 4 núcleos, rodando **só em 32 bits** (`armeabi-v7a`) |
| Memória | 2 GB |
| Tela dos apps | 1920 x 1080 |

O APK leva também a versão de 64 bits e aceita Android 8 ou mais novo, mas **só foi testado nessa TCL**.

## Instalar
Por enquanto a instalação é pelo computador, com o [adb](https://developer.android.com/tools/adb). TV e computador ficam no mesmo Wi-Fi.

1. Na TV, abra **Configurações > Sistema > Sobre** e aperte OK 7 vezes em cima de **Build do SO do Android TV**. Isso libera as **Opções do desenvolvedor**.
2. Em **Opções do desenvolvedor**, ligue a **Depuração USB**. Nessa TCL isso também abre a conexão pelo Wi-Fi, na porta 5555.
3. No computador:
   ```sh
   adb connect IP_DA_TV:5555
   ```
   A TV pergunta se pode confiar no computador: aceite nela.
4. Baixe o `JordyMic-TV-1.0.1.apk` em [Releases](https://github.com/gjordyp/jordymic/releases) e instale:
   ```sh
   adb -s IP_DA_TV:5555 install -r JordyMic-TV-1.0.1.apk
   ```
5. **Desligue a Depuração USB** quando terminar. Ligada, ela deixa a TV aberta a comandos de computadores autorizados.

Pra tirar: desinstale pela própria TV, como qualquer app.

## Cantar
1. Abra o **JordyMic TV** na TV.
2. No celular, abra o JordyMic, toque em **TV** e escolha a sua. Digite o código de 6 números que aparece na tela. Só na primeira vez.
3. Aperte a casinha do controle, abra o YouTube e cante.

O receptor continua ligado por trás do YouTube, mas **não abre sozinho** quando a TV reinicia: abra o app de novo.

## Como funciona
```
celular (microfone) --UDP 47800, assinado--> JordyMic TV --AAudio--> mistura do Android --> alto-falante
                                                            YouTube ---^
```

- **O mesmo motor da LG.** `jni/app.c` inclui o `tv/jordymicd.c` com `JORDYMIC_APP` definido. Pareamento, assinatura dos pacotes, fila contra tremida do Wi-Fi e mistura das vozes são o mesmo código. Só a saída de som muda. O áudio vai assinado, mas não cifrado: a proteção contra escuta é a do próprio Wi-Fi. O protocolo está em [`tv/PROTOCOLO.md`](../PROTOCOLO.md).
- **Tocar junto com o YouTube.** O Android já mistura o som dos apps. O truque é **não pedir foco de áudio**: quem pede faz o YouTube baixar ou parar.
- **Continuar vivo por trás.** O receptor roda num serviço em primeiro plano do tipo `mediaPlayback`, com trava de Wi-Fi em baixa latência.
- **Código de pareamento.** Aparece na tela do receptor ou, com outro app na frente, num aviso por cima.

## Os problemas que apareceram

### Som atrasado
Escrevendo direto no AAudio, o Android 11 recusava a saída rápida (`AUDIO_OUTPUT_FLAG_FAST denied by client`) e a fila passava de 90 ms. A saída rápida só veio com **função de retorno** (data callback), a 48 kHz e blocos de 256 amostras. A fila do app caiu pra uns 11 ms.

### Voz falhando com o Wi-Fi ótimo
Esse foi o mais difícil. O sinal estava forte dos dois lados e mesmo assim a voz engasgava.

- **Medição:** mandando uma pergunta a cada 10 ms pra TV e pro roteador ao mesmo tempo, o roteador respondia liso e a TV sumia por cerca de **90 ms a cada 1,15 segundo**, no relógio.
- **Causa:** o espelhamento de tela (Miracast) da TV deixa o Wi-Fi Direct escutando, esperando um celular aparecer. A TV tem uma antena só, então ela larga o Wi-Fi pra ir escutar.
- **Correção:** `Antena.java` pede `WifiP2pManager.stopPeerDiscovery` enquanto há voz no ar e repete a cada 5 segundos.
- **Prova:** religando a escuta de propósito, as pausas voltaram. Com o app aberto, sumiram.

| Do celular até a TV | Antes | Depois |
|---|---|---|
| Pacotes perdidos (60 enviados) | 3% | 0% |
| Tempo médio de ida e volta | 10,6 ms | 3,5 ms |
| Pior tempo | 95 ms | 8,5 ms |

## O que ainda falta
- **Atraso:** o app estimava 146 ms antes da correção da antena. Só a saída de som da TV responde por uns 110 ms, e isso o app não controla. Falta medir de novo.
- Testar em outro modelo de Google TV.
- Conferir se o espelhamento de tela volta normal depois de cantar.
- Instalar sem computador.

## Compilar
`python gera.py teste` monta um APK depurável, com a chave de debug. Sem `teste`, usa a chave de `android/key.properties`, que não vem no repositório. Escrito pra Windows, com Android SDK, NDK, o Java do Android Studio e Pillow. Ajuste os caminhos no começo do arquivo.
