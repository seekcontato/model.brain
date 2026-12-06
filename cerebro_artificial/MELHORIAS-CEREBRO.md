# MELHORIAS — Cérebro Neural Artificial

Registro do que foi implementado por etapa do plano de referência v1.0
([`../PLANO.md`](../PLANO.md)), com os números de testes. Versão 1.0.0.

## Resumo

- Linguagem: **C11**, só biblioteca padrão + Pthreads.
- Compilação: `make` com `-std=c11 -Wall -Wextra -O2` — **0 erros, 0 warnings**.
- Testes: **566/566 passaram** (`make test`).
- Nada publicado no GitHub (publicação separada, depois).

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
