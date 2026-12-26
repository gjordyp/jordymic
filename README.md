# JordyMic

Transforma o celular Android em **microfone sem fio de karaokê**. A voz sai:

- na **TV LG**, por cima do YouTube, pelo Wi-Fi (precisa de TV com root);
- numa **Google TV**, por cima do YouTube, pelo Wi-Fi (não precisa de root); ou
- numa **caixa de som Bluetooth** (não precisa de root nem de TV).

Até **4 celulares** cantam juntos na mesma TV. Já foi usado com 2.

*English summary at the end.*

## O que funciona hoje

| | Situação |
|---|---|
| Voz na TV LG por Wi-Fi | Testado numa NanoCell de 2020 (webOS 5): atraso de 106 a 111 ms |
| Dois celulares ao mesmo tempo | Testado na mesma TV |
| TV LG LED de 2019 (webOS 4) | Testado com uma versão anterior do receptor, de um celular só |
| Caixa Bluetooth | Funciona, com mais atraso: 366 ms, ou 297 ms no modo rápido |
| Google TV | Testado numa TCL com Android 11, sem root: atraso estimado em uns 146 ms. [Como foi feito](tv/google/README.md) |
| LG sem root, Samsung, Roku | Ainda não. Ideias são bem-vindas |

O atraso muda com o aparelho e com o Wi-Fi. O app tem o botão **Medir atraso**.

## Usar com uma caixa Bluetooth
1. Instale o APK que está em [Releases](../../releases).
2. Escolha **Caixa de som** e conecte.
3. Abra o karaokê no YouTube **do mesmo celular**. Se a música for tocar na TV, ligue o **Modo rápido**.

## Usar com a TV LG

**Antes de começar:** a TV precisa ter root, com acesso SSH. Isso é por sua conta e risco: pode tirar a garantia e, se der errado, estragar a TV. A comunidade [webOS Homebrew](https://www.webosbrew.org/) explica o que existe pra cada modelo. Este projeto não faz root.

1. Baixe `jordymicd` em [Releases](../../releases). É o receptor que roda na TV.
2. Copie pra TV (troque `IP_DA_TV`):
   ```sh
   ssh root@IP_DA_TV 'mkdir -p /var/lib/jordymic && cat > /var/lib/jordymic/jordymicd && chmod 700 /var/lib/jordymic /var/lib/jordymic/jordymicd' < jordymicd
   ```
3. Ligue o receptor. O texto entre aspas é o nome que aparece no celular:
   ```sh
   ssh root@IP_DA_TV 'cd /; setsid /var/lib/jordymic/jordymicd "TV da sala" </dev/null >/tmp/jordymicd.log 2>&1 &'
   ```
4. No celular, no mesmo Wi-Fi, abra o JordyMic, toque em **TV** e escolha a sua. Um código de 6 números aparece na tela da TV: digite no app. Só na primeira vez.
5. Abra o karaokê no YouTube da TV e cante.

O receptor **não liga sozinho** quando a TV reinicia: repita o passo 3.

**Tirar da TV:**
```sh
ssh root@IP_DA_TV 'kill $(pgrep jordymicd); rm -r /var/lib/jordymic'
```

### Não saiu som?
- Veja `/tmp/jordymicd.log` na TV.
- O receptor usa a saída `/dev/snd/pcmC0D7p`. Em outro modelo pode ser outra: passe o caminho depois do nome, por exemplo `jordymicd "TV da sala" /dev/snd/pcmC0D5p`. Se descobrir a do seu modelo, conta pra gente numa Issue.

## Usar com a Google TV
Baixe o `JordyMic-TV` em [Releases](../../releases), instale na TV pelo computador, abra o app nela e pareie o celular com o código. O passo a passo, a TV testada e os problemas que apareceram estão em [tv/google/README.md](tv/google/README.md).

## Dicas
- Use o Wi-Fi de **5 GHz** no celular e deixe a tela acesa. O botão **Travar tela** evita toque sem querer.
- Apitou? Baixe o volume da voz ou afaste o celular da TV. **Cortar microfonia**, nos Ajustes, ajuda.
- TV que manda som pro alto-falante e pra uma caixa Bluetooth ao mesmo tempo atrasa mais.

## Compilar
Precisa do Flutter, do Android SDK e do NDK.
```sh
flutter pub get
flutter run
```
O receptor compila com `sh tv/compila.sh`, escrito pra Windows com Git Bash. No Linux ou no macOS, ajuste no script o caminho do `clang` do NDK.

- `lib/` e `android/`: o app (Flutter, Kotlin e motor de áudio em C++ com Oboe).
- `tv/`: o receptor em C e o [protocolo](tv/PROTOCOLO.md) entre os dois.
- `tv/google/`: o receptor pra Google TV, que reaproveita o mesmo motor em C.
- `tv/test/cliente.py`: celular de mentira, pra testar o receptor.

## Dê seu palpite
Ideia, dúvida ou problema: veja [CONTRIBUTING.md](CONTRIBUTING.md). Segurança: [SECURITY.md](SECURITY.md).

## Licença e créditos
MIT ([LICENSE](LICENSE)). Usa [Flutter](https://flutter.dev) e [Oboe](https://github.com/google/oboe). Não tem ligação com a LG, o Google ou o YouTube.

---

**English:** JordyMic turns an Android phone into a wireless karaoke microphone. The voice plays over YouTube on a rooted LG webOS TV through Wi-Fi (about 110 ms on a 2020 NanoCell), on a Google TV without root (tested on an Android 11 TCL, about 146 ms estimated), or on a Bluetooth speaker, which needs no root. Up to 4 phones can sing at once (tested with 2). Copy `jordymicd` from Releases to the TV, start it over SSH, pair with the 6-digit code shown on screen. The app is in Portuguese; issues and pull requests in English are welcome.
