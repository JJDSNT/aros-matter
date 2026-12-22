# #2709 após a terceira review

Commit local `b321fcd` em `codex/bluetooth-name-review`, sobre a revisão publicada `dd4396e386`. O nome efetivo mais recente da pilha fica no task de cada rádio, separado do nome que uma aplicação pode definir com `BHA_LocalName`. Um evento de configuração com o mesmo nome efetivo retorna antes de alterar o nome, escrever via HCI ou atualizar o anúncio.

Compilação incremental com `make -j8 kernel-bluetooth` e precodacy contra `bbb54dcced` sem achados. Validação em hosted x86_64 com `vbthci.device` e a imagem `37ec9a91d0`, montada em overlay com a biblioteca recompilada. Os três programas em `tests/bluetooth` foram compilados com o SDK dessa imagem.

- [btname](btname.txt) passou 16/16. A mudança de `BGCA_Connectable` preserva o nome definido pela aplicação. O mesmo evento aplica uma mudança em `HOSTNAME` quando o nome da configuração está vazio.
- [btnamebuf](btnamebuf.txt) passou 4/4. A variação de memória é uma leitura informativa da memória livre do sistema e não foi isolada por componente.
- [btnamerace](btnamerace.txt) terminou 30 ciclos de adição e remoção do rádio durante 407.900 mudanças de nome.
