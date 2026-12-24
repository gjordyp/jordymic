# Segurança

Achou uma falha? **Não abra Issue pública.** Use **Security > Report a vulnerability** nesta página.

## O que já se sabe
- O áudio é autenticado, mas **não é cifrado**: quem estiver no mesmo Wi-Fi e conseguir capturar o tráfego pode ouvir.
- O código do pareamento tem 6 números. Quem capturar o tráfego **durante o pareamento** pode descobrir a chave por tentativa. Pareie numa rede em que você confia.
- O receptor roda como root na TV. Não abra a porta UDP 47800 pra internet.
