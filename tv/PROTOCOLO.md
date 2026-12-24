# Protocolo JordyMic (UDP 47800, little-endian)

Cabeçalho de todo pacote: `"JMIC"`, versão `1`, tipo (1 byte). Tamanhos abaixo são depois do cabeçalho.

| Tipo | Quem manda | Conteúdo |
|---|---|---|
| 1 PROCURA | celular (broadcast) | nada |
| 2 AQUI | TV | nome, 32 bytes |
| 3 PAREAR | celular | nP 16 |
| 4 DESAFIO_PAR | TV | nT 16 (e mostra um código de 6 dígitos na tela) |
| 5 PROVA | celular | HMAC(código, "fone" nP nT) 32 |
| 6 PAREADO | TV | HMAC(chave, "ok") 32 |
| 7 RECUSADO | TV | motivo 1 (1 código errado, 2 expirou, 3 chave desconhecida, 4 espere) |
| 8 OLA | celular | id 4, nP 16 |
| 9 DESAFIO | TV | nP 16, nT 16 |
| 10 AUDIO | celular | seq u32, ts u32 (ms do celular), 240 amostras s16 mono 48 kHz, mac 8 |
| 11 ESTADO | TV | ts u32 do último áudio, espera u16 (ms), fila u16 (décimos de ms), saída u16 (décimos de ms), perdidos u32, recebidos u32, flags u8 (1 = saída ocupada), mac 8 |
| 12 FIM | celular | seq u32, mac 8 |

- `chave = HMAC(código, "chave" nP nT)`; `id = HMAC(chave, "id")[0..4]`
- `sessão = HMAC(chave, "sessao" nP nT)`; `mac = HMAC(sessão, pacote sem o mac)[0..8]`
- `seq` só cresce; pacote repetido ou velho é descartado. A sessão nova só derruba a anterior do mesmo celular, e só depois do primeiro áudio com mac válido. Celulares diferentes tocam juntos (até 4).
- O áudio vai autenticado, mas não cifrado: a proteção contra escuta é a do próprio Wi-Fi.
