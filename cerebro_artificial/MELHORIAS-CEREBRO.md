# MELHORIAS — Cérebro Neural Artificial

Registro do que foi implementado por etapa do plano de referência v1.0
([`../PLANO.md`](../PLANO.md)), com os números de testes. Versão 1.0.0.

## Resumo

- Linguagem: **C11**, só biblioteca padrão + Pthreads.
- Compilação: `make` com `-std=c11 -Wall -Wextra -O2` — **0 erros, 0 warnings**.
- Testes: **675/675 passaram** (`make test`): 566 das etapas 1–10 + 109 do aprendizado autônomo.
- Nada publicado no GitHub (publicação separada, depois).

## Aprendizado autônomo (novo)

O cérebro aprende SOZINHO lendo textos em português, sem o usuário
ensinar fato por fato:

- `learning/knowledge_gap.c`: lacunas de conhecimento (curiosidade
  funcional). Quando `brain_respond` devolve 0 para uma pergunta, a
  pergunta é registrada como lacuna com palavras-chave, contador de
  vezes perguntada e uma intenção de aprendizado no IntentionManager
  (prioridade 6, orçamento 5, limite 100 ciclos, origem
  "curiosidade"). Quando um fato aprendido depois tem sujeito ou
  objeto igual a uma palavra-chave da pergunta, a lacuna é resolvida
  e a intenção concluída. Perguntas repetidas incrementam o contador
  sem duplicar a lacuna; "olá" e frases sem "?" nem palavra
  interrogativa não viram lacuna. Máximo de 128 lacunas; lacunas são
  estado da sessão (não vão para o checkpoint).
- `learning/autonomous_learning.c`: leitura frase por frase (separa
  por `.`/`!`/`?`/quebra de linha, buffer de 2048 bytes por frase).
  Ignora linhas vazias e lixo (menos de 4 bytes, sem letras, ou com
  menos de 2 palavras). De cada frase válida aprende: (a) palavras
  novas no léxico via `brain_learn_text` (Alfabeto Breg — sem
  reinventar o tokenizer); (b) fatos `"X é Y"` (via
  `brain_learn_text`), `"X são Y"` e `"X de Y"` na memória semântica
  (ex.: de *"A capital da França é Paris"* saem `capital é paris` e
  `capital de frança`), com relação `é-um`/`parte-de` na rede
  semântica; (c) episódios do texto (via `brain_learn_text`); (d)
  associações entre os conceitos de conteúdo vizinhos na mesma
  frase. Leitura em lotes de **50 frases** (`AUTO_LOTE_FRASES`): a
  cada lote faz um `brain_tick` para não travar o chat em arquivos
  grandes. Não inventa fatos: só registra o que está escrito.
- `auto_learn_folder` (`--auto`): percorre os `.txt` de uma pasta
  com `opendir`/`readdir` (ordem alfabética, no máximo 1000 arquivos,
  só arquivos regulares), mostra o progresso em pt-BR por arquivo e
  no total, e salva um checkpoint no final — em `<pasta>/checkpoint`
  por padrão, ou no diretório passado.
- Limites de segurança: antes de cada frase, `auto_limites_ok`
  verifica a permissão de aprendizado, neurônios e sinapses (via
  `limits_check_*`) e uma estimativa de RAM (neurônios, sinapses,
  léxico, fatos, episódios, associações, conceitos, relações e
  experiências); se um limite for atingido, a leitura para e avisa o
  motivo. Testado forçando `max_neurons = 1` e `allow_learning = 0`.
- `main.c`: novos comandos de chat `/ler <arquivo.txt>`, `/lacunas`
  e `/auto <pasta> [checkpoint]`; novas flags `--ler <arquivo.txt>`
  (aprende e entra no chat — funciona com `echo ... |`) e
  `--auto <pasta> [checkpoint]` (aprende, salva e sai). `/aprender`
  também verifica lacunas após ensinar. `communication/dialogue.c`:
  o contexto passou a consultar também as relações `"são"` e `"de"`
  (antes só `"é"`), para os fatos novos serem respondidos.
- `core/brain.{h,c}`: campo `KnowledgeGaps *gaps` criado/destruído
  junto com o cérebro.
- `data/fatos_exemplo.txt`: arquivo de exemplo com 5 fatos em
  português para o teste real.
- Testes: `tests/test_autonomous.c` — **109/109**: ler texto com
  fatos "é/são/de" e responder depois; lixo ignorado; lacuna
  registrada ao não saber (com intenção) e resolvida após ler a
  resposta; ler arquivo (e falha sem quebrar em arquivo inexistente);
  `--auto` sobre pasta com 2 `.txt` (`.md` ignorado) e checkpoint
  carregado de volta; limites.
- Teste real (binário compilado, via pipe): com
  `data/fatos_exemplo.txt` (5 fatos), as 5 perguntas antes do `/ler`
  deram "Não sei" e viraram 5 lacunas; o `/ler` aprendeu 5 frases,
  18 palavras novas, 7 fatos novos, 5 episódios, 8 associações e
  resolveu as 5 lacunas; depois, as 5 perguntas foram respondidas
  ("paris", "bebida", "satélite", "animais", "eiffel"). O `--auto`
  sobre uma pasta com 2 `.txt` aprendeu 4 frases e 4 fatos e salvou
  o checkpoint, que carregado de volta respondeu sobre o que leu.

## Correção: checkpoint com `mkdir -p` (bug do Termux)

- Bug real no telefone: `make test` no Termux passou 559 testes, mas
  o `test_brain` falhou em 7, todos no checkpoint — `brain_save`
  retornava 0 no diretório `/tmp/cerebro_teste_checkpoint`. Causa:
  `garantir_diretorio()` em `storage/checkpoint.c` fazia um único
  `mkdir(dir, 0755)`; se o diretório pai não existisse (no Termux o
  `/tmp` pode não existir ou não ser gravável), o `mkdir` falhava
  com ENOENT e o save inteiro falhava, derrubando também o load e a
  restauração do léxico/nome/tick.
- Correção em `storage/checkpoint.c`: `garantir_diretorio()` agora é
  recursivo (estilo `mkdir -p`) — cria cada componente pai que
  faltar, tolera EEXIST e confirma no fim que o caminho é um
  diretório. Validado salvando em `/tmp/cerebro_nested/a/b/c`
  (pais inexistentes): checkpoint salvo com os 7 arquivos.
- Correção em `tests/test_brain.c`: o diretório fixo
  `/tmp/cerebro_teste_checkpoint` virou um caminho portátil — usa
  `$TMPDIR` quando existir, senão `./cerebro_teste_checkpoint` no
  diretório atual — e o diretório de teste é removido ao final do
  teste (arquivos + `rmdir`, melhor esforço). O mesmo padrão
  (`$TMPDIR` ou `./`) foi usado em `tests/test_autonomous.c`.
- Resultado: `test_brain` voltou a **82/82** na VM e o total ficou
  em **675/675**.

## Por etapa

### Etapa 1 — Núcleo neural
- `core/neuron.c`: neurônio com ID, ativação, potencial, energia,
  importância, idade, região, vivo/morto, plasticidade e especialização.
  Integração com `tanh`, gasto de energia, morte por energia zerada,
  mudança de especialização só com plasticidade ≥ 0,3.
- `core/synapse.c`: peso, força, taxa de aprendizado, histórico de
  ativação, ativa/inativa; fortalecer/enfraquecer com limites 0–1.
- `core/neural_network.c`: rede com crescimento dinâmico, propagação
  (sinapse ativa transmite `ativação × peso × força`), snapshot e
  restauração de pesos (2 floats por sinapse).
- `core/neural_region.c`: regiões com várias redes e comunicação entre
  redes. A região não é dona das redes (quem cria, destrói).
- `core/scheduler.c`: fila circular com mutex, execução FIFO em lotes.
- Testes: `tests/test_neurons.c` — **152/152**.

### Etapa 2 — Alfabeto e linguagem
- `language/breg_alphabet.c`: Alfabeto Breg v1.0 com os 62 IDs exatos
  (espaço, quebra de linha, 11 pontuações, 10 números, 26 letras,
  13 acentos). Entrada UTF-8, maiúsculas viram minúsculas, caracteres
  fora do alfabeto não têm ID.
- `language/character_network.c`: bigramas de IDs Breg, previsão do
  próximo caractere.
- `language/lexical_network.c`: léxico com ID próprio por palavra,
  reforço por uso, decaimento.
- `language/morphology.c`: sílabas (com dígrafos e encontros
  consonantais), prefixo, sufixo, radical, infinitivo.
- `language/semantic_network.c`: conceitos e relações
  (é-um, relacionado, parte-de, oposto); aprende "X é Y".
- `language/syntax_network.c`: divisão de frases e montagem
  sujeito-verbo-objeto.
- `language/word_generator.c`: cria palavras novas combinando sílabas
  aprendidas; registra no léxico.
- `language/autoregressive.c`: bigramas de palavras, previsão da
  próxima palavra e geração de sequências.
- Testes: `tests/test_language.c` — **129/129**. Validado também com
  AddressSanitizer e UBSan (sem erros de memória).

### Etapa 3 — Memória distribuída
- `memory/distributed_memory.c`: padrões distribuídos de neurônios,
  recall por pista parcial (score = interseção/tamanho), reforço.
- `memory/episodic_memory.c`: episódios com tick e importância,
  recentes e busca por termo.
- `memory/semantic_memory.c`: fatos sujeito-relação-objeto com
  confiança; consulta devolve "não sei" quando ausente.
- `memory/associative_memory.c`: associações bidirecionais com força.
- `memory/consolidation.c`: reforça padrões importantes (≥ 0,7) e
  transfere episódios importantes para fatos semânticos.
- `memory/forgetting.c`: remove padrões fracos sem uso há > 50 ciclos;
  importância ≥ 0,8 nunca é tocada (proteção).
- Testes: `tests/test_memory.c` — **67/67**.

### Etapa 4 — Pensamento duplo
- `cognition/verbal_thought.c`: formula a resposta com o contexto da
  memória; admite não saber quando não há contexto.
- `cognition/internal_thought.c`: notas internas, detecção de
  contradição (negação de algo afirmado) e de conhecimento ausente.
- `cognition/association.c`: associações via rede semântica e memória
  associativa.
- `cognition/self_correction.c`: detecta resposta vazia, incompleta,
  sem evidência ou de baixa confiança; corrige com ressalva.
- Testes cobertos em `test_learning.c` e `test_brain.c`.

### Etapa 5 — Raciocínio e autorregressão
- `cognition/reasoning.c`: divide problemas, avalia hipóteses por
  sobreposição com evidências, resolve com confiança 0,6–0,9 e
  **diz que não sabe** quando os fatos não bastam (não inventa).
- `cognition/planning.c`: planos com objetivo, etapas e passo atual.
- `language/autoregressive.c`: ver Etapa 2.
- Testes cobertos em `test_learning.c` e `test_brain.c`.

### Etapa 6 — Aprendizado contínuo
- `learning/experience.c`: experiências tipadas (fato, hipótese,
  previsão, feedback confirmado).
- `learning/plasticity.c`: regra de Hebb e plasticidade na rede.
- `learning/continuous_learning.c`: thread em segundo plano com fila e
  mutex, snapshots de parâmetros; modo síncrono para testes.
  No chat, o motor não é iniciado (evita concorrência com o diálogo);
  experiências são enfileiradas e aplicadas sob demanda.
- Testes cobertos em `tests/test_learning.c` — **136/136**.

### Etapa 7 — Metabolismo cognitivo
- `metabolism/cognitive_metabolism.c`: estados (repouso, percepção,
  conversação, pensamento, pensamento profundo, aprendizado,
  consolidação, recuperação), gasto/recuperação de energia, profundidade
  adaptativa 1–8 pela complexidade.
- `metabolism/energy_budget.c`: orçamento com reserva.
- `metabolism/activity_control.c`: limita neurônios ativos aos mais
  importantes.
- Testes cobertos em `test_learning.c`.

### Etapa 8 — Neurogênese e morte neural
- `learning/neurogenesis.c`: demanda por saturação (fração de neurônios
  com ativação > 0,8); cria neurônio quando a demanda justifica.
- `learning/neural_death.c`: poda neurônios de baixa importância e
  baixa ativação, desativando suas sinapses; preserva o importante.
- Testes cobertos em `test_learning.c`.

### Etapa 9 — Intencionalidade
- `cognition/intention.c`: intenções com prioridade, estado, orçamento,
  origem e limite de ciclos; controlador recusa novas intenções acima
  de `max_active` e expira as que estouram o limite.
- Testes cobertos em `test_learning.c`.

### Etapa 10 — Integração
- `core/brain.c`: agrega 4 regiões, todos os subsistemas, ciclo
  (`brain_tick` com consolidação/esquecimento a cada 10 ticks),
  `brain_learn_text`, `brain_respond`, `brain_stats`, save/load.
- `communication/dialogue.c`: ciclo completo — metabolismo →
  pensamento interno → verbal → autocorreção → resposta, com
  aprendizado em segundo plano e personalidade formal ("Senhor").
- `storage/neural_storage.c`: binário versionado (magic `CBRAIN` +
  versão 1).
- `storage/vocabulary_storage.c`: vocabulário em texto legível.
- `storage/checkpoint.c`: checkpoint com `networks.bin`,
  `vocabulary.txt`, `facts.txt`, `episodes.txt`, `concepts.txt`,
  `relations.txt` e `brain.json`. Restaura léxico, rede, fatos,
  episódios, conceitos, relações, nome e tick (verificado de ponta a
  ponta no chat).
- `security/permissions.c` e `security/limits.c`: permissões e limites
  padrão (10.000 neurônios, 100.000 sinapses, 512 MB, 100 ciclos,
  10 intenções).
- `main.c`: chat de terminal em pt-BR com comandos `/sair`, `/status`,
  `/memoria`, `/aprender`, `/pensar`, `/salvar` e `--carregar`.
- `Makefile`: alvos `all`, `test` e `clean`.
- Testes: `tests/test_brain.c` — **82/82**.

## Correções feitas na integração

- 8 warnings `-Wstringop-truncation` / `-Wformat-truncation` nos
  módulos de linguagem, memória e cognição foram corrigidos trocando
  `strncpy` por `snprintf` com precisão limitada e adicionando
  `<stdio.h>` onde faltava. Build final: **0 warnings**.
- O checkpoint original só restaurava léxico e rede; foi estendido
  para persistir também fatos, episódios, conceitos e relações, para o
  cérebro lembrar do que aprendeu após recarregar.

## O que é simulação simplificada (honestidade técnica)

- Neurônios de estado contínuo (tanh); sem spiking neurons.
- Pensamento interno é avaliação/associação computacional, não
  consciência.
- Linguagem aprendida de exemplos pequenos e regras simples; sem
  fluência geral de um modelo de linguagem grande.
- Aprendizado em segundo plano existe como motor com thread, mas o
  chat usa o modo enfileirado (a thread não compete com o diálogo).
