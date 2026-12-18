# model.brain — Cérebro Neural Artificial

Protótipo experimental em C11 de um cérebro artificial modular. Reúne redes neurais pequenas, processamento de linguagem, memória episódica e semântica, geração de respostas e aprendizado incremental. Não é um modelo de linguagem de grande escala nem substitui um assistente geral.

## Compilar e testar

No Linux ou Termux, com GCC, Make e pthreads disponíveis:

```sh
cd cerebro_artificial
make
make test
```

O executável fica em `cerebro_artificial/build/cerebro`. A suíte inclui testes de módulos, conversação, treino, persistência e aprendizado em segundo plano.

## Iniciar uma conversa

```sh
./build/cerebro
```

O cérebro começa com algumas frases simples de conhecimento. Exemplos de comandos durante a conversa:

- `/aprender cachorro é animal` — registra conhecimento confirmado.
- `/status` — mostra contagens e estado atual.
- `/memoria` — mostra episódios recentes.
- `/salvar ./meu_checkpoint` — grava um checkpoint.
- `/sair` — encerra.

Também é possível iniciar com um checkpoint (`--carregar <diretório>`), ler um arquivo antes do chat (`--ler <arquivo.txt>`), aprender de uma pasta (`--auto <pasta> [checkpoint]`) ou treinar/retomar um corpus (`--treinar` e `--retomar`). Use `./build/cerebro --ajuda` para ver a sintaxe completa.

## Aprendizado em segundo plano

O worker de aprendizado contínuo inicia automaticamente quando o cérebro é criado. Ele consome experiências enfileiradas e aplica plasticidade à rede adaptativa enquanto a conversa continua. Um lock compartilhado coordena essa atualização com respostas, ticks, treino síncrono e checkpoints; a fila usa um lock separado para que a thread não bloqueie o envio de novas experiências enquanto atualiza a rede. Ao encerrar o worker, experiências pendentes são drenadas antes do retorno.

O conteúdo linguístico e as memórias continuam sendo atualizados no fluxo normal de aprendizado do cérebro; o worker aplica plasticidade sináptica à rede adaptativa. O checkpoint atual preserva a rede linguística e o conhecimento descrito no código de armazenamento.

## Estrutura

O código principal está em `cerebro_artificial/`, organizado em `core/`, `learning/`, `language/`, `memory/`, `communication/` e `storage/`. O plano arquitetural mais amplo está em [`PLANO.md`](PLANO.md).
