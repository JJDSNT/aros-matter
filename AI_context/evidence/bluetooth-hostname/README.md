# Nome local Bluetooth segue o hostname (B93-B96), hosted x86_64

Base: AROS `37ec9a91d0`, par `~/aros-sdk/hosted-x86_64/2026-12-12-37ec9a91d0-image`.
"before" = imagem de referência (`guest/`); "after" = cópia com `Libs/bluetooth.library`
e `Prefs/Bluetooth` da branch `bluetooth-hostname-name` (build só de `kernel-bluetooth`, 48 s).
Rádio: `DEVS:Bluetooth/vbthci.device` unidade 0.

- `btname-*.txt`: `tests/bluetooth/btname.c` (precedência e mudanças). Antes 3/14, depois 14/14.
  No antes o nome nunca segue o HOSTNAME, e limpar o nome próprio deixa o rádio com nome vazio.
  Re-adicionado, o rádio leva o FQDN inteiro (`gamma.example`).
- `arostcp-*.txt`: `tests/bluetooth/arostcp.script`. O rádio sobe antes da rede, o AROSTCP
  define `arosbox.arosnet` e depois `hostname delta.example`. Antes: AROS/AROS/AROS.
  Depois: AROS/arosbox/delta.
- `btlog-after.txt`: o log do stack, uma linha "local name" por troca.
