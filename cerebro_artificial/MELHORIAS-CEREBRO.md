# MELHORIAS — Cérebro Neural Artificial

Registro do que foi implementado por etapa do plano de referência v1.0
([`../PLANO.md`](../PLANO.md)), com os números de testes. Versão 1.2.0.

## Resumo

- Linguagem: **C11**, só biblioteca padrão + Pthreads.
- Compilação: `make` com `-std=c11 -Wall -Wextra -O2` — **0 erros, 0 warnings**.
- Testes: **957/957 passaram** (`make test`): 567 das etapas 1–10 + 110 do aprendizado autônomo + 45 do modo de treino + 69 das respostas melhores + 71 da resposta generativa + 95 da resposta autorregressiva (1.2.0).
- Nada publicado no GitHub (publicação separada, depois).

## Resposta autorregressiva de verdade (1.2.0, novo)

O cérebro agora responde como **modelo autorregressivo de verdade**:
gera a resposta palavra por palavra com o preditor, em vez de buscar
uma resposta pronta na memória. A ordem da resposta virou:

1. **Saudação e identidade** (como antes, direto).
2. **GERAÇÃO:** o preditor compõe a resposta a partir das palavras
   da pergunta; a melhor lembrança **guia** a geração (as palavras
   dela viram sementes extras e o candidato mais próximo dela
   vence) em vez de entregar a resposta pronta.
3. **Melhor lembrança** (limiar 2,0) só se a geração não conseguir
   compor nada.
4. **"Não sei" + lacuna** (como antes) se nada funcionar.

- **Fato com objeto completo (bug real, corrigido):** `extrair_fato`
  (`core/brain.c`, usado pelo `/ler`) guardava só a **última
  palavra** como objeto do fato — "Funcionar é processar palavras
  para gerar respostas." virava (funcionar, é, respostas) e o
  cérebro respondia "funcionar é respostas.". Agora guarda a frase
  completa ("processar palavras para gerar respostas"). E os fatos
  **já aprendidos** com o bug são **reparados automaticamente no
  carregamento do checkpoint**: para cada fato "é" de objeto de uma
  palavra só, o carregador procura o episódio "Aprendeu: ..."
  correspondente, extrai o objeto completo dele e corrige o fato
  em memória (sem mudar o formato do checkpoint — `networks.bin`
  continua v1, mesmos arquivos). Fatos legítimos de uma palavra
  ("capital é paris") não mudam. Checkpoints antigos
  (`cerebro_treinado`, `cerebro_treinadooi`) continuam carregando e
  se autocorrigem ao abrir.
- **Trigrama com backoff:** o preditor olha as **duas** palavras
  anteriores quando há dados; sem trigrama, cai para o bigrama
  (`autoreg_predict_next2`). Os trigramas são reconstruídos dos
  episódios no chat como já era feito com os bigramas — o formato
  do checkpoint não mudou. Com o trigrama, "dorme" não confunde
  "o gato dorme no sofá" com "o cachorro dorme na cama".
- **Sem emenda de frases (achado do teste manual):** a partir do
  segundo passo a geração usa **só o trigrama** — sem ele, a frase
  para em vez de emendar duas frases diferentes pelo bigrama. Sem
  essa regra, "o que o gato come?" gerava "Comer arroz e feijão é
  um animal." (o bigrama "feijão → é", de "O feijão é um
  alimento.", emendava "Comer arroz e feijão." com "é um
  animal."). Agora gera "Comer arroz e feijão." — o trigrama só
  existe quando as duas palavras foram vistas juntas numa mesma
  frase aprendida, então ele é o sinal de que a frase continua.
- **Guia vence por proximidade (achado do teste manual):** com
  guia, vence o candidato com **mais palavras em comum com a
  lembrança**; em empate, o mais longo; depois, o de maior
  confiança média. Sem guia, vale a regra antiga (mais longo,
  depois confiança). Sem isso, "qual é a capital da frança?"
  gerava "Capital do brasil é um animal." (6 palavras) em vez de
  "Capital da frança é paris." (5 palavras, o guia).
- **Raiz da palavra + abreviações:** `morph_mesmo_radical` casa
  "funcionar"/"funciona"/"funciono", "gatos"/"gato",
  "dormem"/"dorme" (radical + caudas do mesmo paradigma) e a
  entrada expande "vc"→"você", "tb"→"também", "pq"→"porque",
  "q"→"que", "td"→"tudo", "hj"→"hoje", "blz"→"beleza",
  "obg"→"obrigado", "vlw"→"valeu", "pf"→"por favor". A resposta
  mostra a palavra original aprendida. Duas travas contra
  colisões do radical: palavras de função não casam por radical
  ("come"/"como" têm o mesmo radical "com" — sem a trava, "o que
  o gato come?" casava com "Como você funciona?" e gerava a
  resposta errada) e as caudas têm que ser do mesmo paradigma
  ("frança"/"francês" partilham "franc", mas "a" e "es" são de
  paradigmas diferentes — sem a trava, "qual é a capital da
  frança?" era dado como conhecido por causa de "O francês é uma
  língua." e gerava a capital errada). Palavras com menos de 4
  letras não são normalizadas.
- **Fatos secos protegidos:** "qual é a capital da frança?"
  continua respondendo "paris" — agora "Capital da frança é
  paris.", gerada e guiada pela lembrança (o episódio "A capital
  da França é Paris." tem sobreposição 2 com a pergunta e vira o
  guia). Se a geração falhasse, o fallback da lembrança
  responderia. Pergunta impossível continua "não sei" + lacuna.
- **Desempenho:** 9,46 ms/resposta com 1302 episódios no build
  normal (limite do teste: 20 ms) — mais lento que os 3,66 ms da
  1.1.1, porque a geração agora roda para toda pergunta e o
  ranking por guia compara radicais; ainda ~2x dentro do limite.
  Sob ASan/UBSan os testes de geração, autorregressivo e cérebro
  passam limpos; o teste de respostas falha só a asserção de
  desempenho sob ASan (73 ms — o ASan é ~8x mais lento, não é
  regressão real).
- **Dados:** `data/fatos_mundo.txt` ganhou as capitais que
  faltavam (França/Paris, Japão/Tóquio, Alemanha/Berlim,
  Portugal/Lisboa, Espanha/Madri, Itália/Roma, EUA/Washington,
  Argentina/Buenos Aires, China/Pequim, Rússia/Moscou) — 89 para
  99 fatos. O teste manual da 1.2.0 precisa delas: antes, "qual é
  a capital da frança?" nem podia ser respondida com "paris"
  porque nenhum dataset ensinava Paris.

Antes/depois (teste manual, `/ler` de `dataset_como_funciono.txt`,
`dataset_conversas_dia_a_dia.txt` e `fatos_mundo.txt`):

| Pergunta | Antes (1.1.1) | Depois (1.2.0) |
| --- | --- | --- |
| como vc funcionar | "Não sei responder isso ainda, Senhor." (ou "funcionar é respostas." pela memória) | "Funcionar é processar palavras para gerar respostas." (gerada) |
| como você funciona? | "Você pode me explicar o equilíbrio de ensinar e aprender e." (gerada, cadeia errada) | "Funcionar é processar palavras para gerar respostas." (gerada) |
| o que o gato come? | "Gato dorme no sofá." (gerada) | "Comer arroz e feijão." (gerada — o que o gato come nunca foi ensinado; é um fragmento coerente, não a resposta certa) |
| qual é a capital da frança? | "a capital da frança é paris." (memória, minúscula) | "Capital da frança é paris." (gerada, guiada pela lembrança) |
| qual é a capital do japão? | "Não sei responder isso ainda, Senhor." (japão desconhecido) | "Japão é tóquio." (gerada — agora ensinado em `fatos_mundo.txt`) |
| quem te criou? | "Fui criado pelo Sergio, Senhor." | "Fui criado pelo Sergio, Senhor." (sem mudar) |

- **Honestidade técnica (limite que resta):** o gerador ainda é
  um n-grama guloso — só repete sequências que já viu e pode
  compor uma frase plausível com o sentido errado (ex.: "Comer
  arroz e feijão." para "o que o gato come?" — o gato nunca teve a
  dieta ensinada). A memória guia, mas não verifica o sentido: se
  a cadeia mais forte estiver errada, a resposta sai errada com
  confiança. O radical simples ainda pode colapsar palavras
  diferentes que partilham o prefixo ("casa"/"caso" → "cas") — o
  casamento por radical soma ao exato, nunca o substitui. E a
  geração prefere o candidato mais próximo do guia: quando o guia
  é um episódio curto, a resposta tende a reproduzi-lo em vez de
  compor algo novo.

## Resposta generativa (novo)

> **Ordem da 1.1.1** (histórico): saudação/identidade → melhor
> lembrança → geração → "não sei". A **1.2.0 inverteu** a ordem —
> geração primeiro, memória como guia (ver seção acima).

O cérebro agora **compõe frases com as palavras que já aprendeu**,
em vez de só lembrar uma frase pronta ou dizer "não sei". A ordem
da resposta virou:

1. **Saudação e identidade** (como antes, direto).
2. **Melhor lembrança** (como antes, limiar 2,0).
3. **Geração:** se nenhuma lembrança passar do limiar, o preditor
   autorregressivo (bigramas) gera uma frase a partir das palavras
   da pergunta, seguindo a continuação mais provável (gulosa).
4. **"Não sei" + lacuna** (como antes) se a geração também não
   conseguir compor nada.

- **Sementes (1.1.1):** um candidato por palavra de conteúdo da
  pergunta, todos avaliados; vence a frase válida mais longa (após
  o corte do fim); em empate, a de maior confiança média dos
  bigramas. A escolha é determinística (ordem fixa das sementes, da
  última para a primeira, e desempate estrito). Só palavras de
  conteúdo viram semente — pronomes como "você" não viram mais:
  a semente "você" puxava a cadeia mais forte dos datasets antigos
  ("Você pode me explicar o equilíbrio de ensinar e aprender e."),
  sem relação com a pergunta. Verbos lexicais valem como semente
  ("como vc pode" usa "pode") — só artigos, preposições, pronomes,
  palavras de pergunta e auxiliares não são semente.
- **Paradas:** no máximo 20 palavras, mínimo 3; para quando não há
  continuação conhecida, quando a confiança da previsão cai abaixo
  de 0,10, quando o par (anterior → próxima) se repete (ciclo: "o
  gato o gato...") ou antes da mesma palavra 3 vezes seguidas. A
  frase sai com a primeira letra maiúscula e ponto final.
- **Corte do fim (1.1.1):** a frase gerada nunca termina numa
  palavra de função (e, de, o, a, os, as, um, uma, para, com, que,
  em, se, me, te, no, na, do, da, por, ao, à, ou, mas, como). Ao
  parar, o corte volta até a última palavra de conteúdo; se
  restarem menos de 3 palavras, a geração é tratada como falha e o
  cérebro cai em "não sei" + lacuna. Caso real que motivou: "como
  você funciona?" gerou "Você pode me explicar o equilíbrio de
  ensinar e aprender e." — o "e" final pendurado.
- **Trava de assunto desconhecido:** se a pergunta tem uma palavra
  de conteúdo que o cérebro nunca viu, a geração nem tenta —
  "qual é a capital do japão?" continua "não sei" (e não vira
  "capital é paris" só porque "capital" é conhecido). A confiança
  da resposta gerada é 0,5 (memória: 0,8).
- **Checkpoint carregado também gera:** o checkpoint não salva os
  bigramas (`networks.bin` v1 não tem esse dado), então o diálogo
  reconstrói os bigramas dos episódios na primeira resposta que
  precisar do preditor (`checkpoint_reconstruir_bigramas`, só
  episódios "Aprendeu: ..."). Logs de conversa ("Usuário: ...")
  não alimentam o preditor — senão a própria pergunta viraria
  vocabulário conhecido e o cérebro ecoaria perguntas. A
  reconstrução é preguiçosa e só no chat: reconstruir em todo
  `brain_load` somaria +1 aos bigramas a cada retomada de treino e
  quebraria a igualdade entre treino direto e treino em etapas
  (os fatos gerariam bigramas que nunca ocorreram nas frases,
  como "capital → de"). O formato do checkpoint **não mudou**.
- **Honestidade técnica:** a geração é um bigrama guloso — ela só
  repete sequências que já viu, seguindo a cadeia mais forte a
  partir da semente. Ela pode compor uma frase gramaticalmente
  plausível mas com o sentido errado (ex.: responder "Gato dorme
  no sofá." para "o que o gato come?"). É um gerador, não um
  oráculo: a resposta gerada não é garantia de resposta correta.
  A memória continua vencendo sempre que há lembrança forte — a
  geração só entra quando não há.
- **Limite encontrado no teste real (1.1.1, fora do gerador):** no
  teste manual com `data/dataset_como_funciono.txt`, "como você
  funciona?" e "como vc funcionar" não chegam na geração: a memória
  responde antes com o fato "funcionar é respostas." — um fato
  malformado. A causa está em `core/brain.c` (`extrair_fato`, usado
  pelo `/ler`): o objeto do fato é só a **última palavra** da frase,
  então "Funcionar é processar palavras para gerar respostas."
  vira (funcionar, é, respostas). **Corrigido na 1.2.0** (ver seção
  acima): objeto completo + reparo automático dos fatos já
  aprendidos no carregamento do checkpoint.

Antes/depois (binário real, mesmo corpus de 5 frases):

| Pergunta | Antes | Depois |
| --- | --- | --- |
| o que o gato come? | "Não sei responder isso ainda, Senhor." | "Gato dorme no sofá." (gerada) |
| como vc pode | "Não sei responder isso ainda, Senhor." | "Pode me ajudar." (gerada; teste com o corpus de diálogos) |
| qual é a capital do japão? | "Não sei responder isso ainda, Senhor." | "Não sei responder isso ainda, Senhor." (trava de assunto desconhecido) |
| qual é a capital da frança? | "a capital da frança é paris." (memória) | "a capital da frança é paris." (memória, sem mudar) |
| quem te criou? | "Fui criado pelo Sergio, Senhor." | "Fui criado pelo Sergio, Senhor." (sem mudar) |

## Respostas melhores (novo)

O diálogo (`communication/dialogue.c`) foi reescrito para responder
com a **melhor lembrança**, numa frase só:

- **Ranking:** fatos e episódios são ranqueados numa única passada
  por relevância — palavras em comum com a pergunta (com casamento
  por radical: mesma palavra ou 4 letras iniciais iguais, sem
  acento), confiança do fato e recência (o mais recente desempata).
  A relação "de" vale menos (parte-de não responde "o que é?") e
  perguntas passadas ("Você: ...", "Pessoa: ...") e logs de conversa
  ("Usuário: ...") nunca viram resposta.
- **Limiar de relevância:** abaixo de 2,0 pontos o cérebro diz
  "não sei" em vez de trazer qualquer coisa parecida. Um fato só
  responde com 1 palavra em comum quando a pergunta tem uma única
  palavra de conteúdo ("o que é o cachorro?"); com 2+ palavras,
  1 em comum não basta — "qual é a capital do japão?" não responde
  mais "capital é paris". O pedido de Need for Speed não traz mais
  memórias de "estude em blocos curtos".
- **Identidade:** conhecimento inicial do cérebro (não depende de
  treino): "quem é você?" → "Eu sou o Cérebro Neural, Senhor.";
  "quem te criou?" → "Fui criado pelo Sergio, Senhor."
- **Saudações:** "oi", "olá", "eai", "bom dia", "boa tarde",
  "boa noite" (maiúsculas/minúsculas) recebem uma saudação de volta,
  não "não sei". Saudações com mais texto ("oi tudo bem") continuam
  buscando a memória — e respondem com a melhor frase aprendida.
- **Desempenho:** pré-filtro por prefixo de 4 letras (strstr no texto
  dobrado) antes de tokenizar cada episódio: a maioria dos episódios
  é descartada sem comparar palavras. Medido com ~1.008 episódios,
  1.200 respostas: **antes ~0,70 ms/resposta, depois ~0,47 ms/resposta**
  (na VM; o teste `test_respostas` mede 0,48 ms com 1.302 episódios
  e exige menos de 20 ms por resposta, folga para o telefone).
- **Compatibilidade de checkpoints (não zera o treino):** o formato
  do checkpoint **não mudou** — mesma versão do `networks.bin`
  (`NEURAL_STORAGE_VERSION == 1`), mesmos arquivos
  (`networks.bin`, `vocabulary.txt`, `facts.txt`, `episodes.txt`,
  `concepts.txt`, `relations.txt`, `brain.json`). Checkpoints salvos
  pela versão anterior continuam carregando; `test_respostas` inclui
  um teste que monta um checkpoint no formato antigo (v1) e o carrega
  na versão nova, conferindo léxico, fatos, episódios e a resposta.
  O treino fica na pasta do checkpoint (no telefone do usuário), não
  no código — `git pull` não apaga os checkpoints.

Antes/depois (binário real, mesmo corpus de 10 frases):

| Pergunta | Antes | Depois |
| --- | --- | --- |
| quem te criou? | despejava "Você: Quem é você / Quem criou você" | "Fui criado pelo Sergio, Senhor." |
| oi tudo bem | "Assistente: Tudo bem, obrigado" duas vezes | "tudo bem, obrigado." |
| oi | "Não sei responder isso ainda, Senhor." | "Olá, Senhor." |
| need for speed... | memórias sem relação ("estude em blocos curtos") | "Não sei responder isso ainda, Senhor." |
| qual é a capital da frança? | fato certo enterrado num despejo | "a capital da frança é paris." |
| qual é a capital do japão? | "capital é paris" (errado) | "Não sei responder isso ainda, Senhor." |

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

## Modo de treino (/treinar)

O cérebro usa os arquivos como **treino de verdade**, não só como
memorização de linhas — novo comando `/treinar <arquivo.txt>
[epocas] [frases_por_etapa] [dir] [max_etapas]` e flags `--treinar`
e `--retomar`, em `learning/training.c` (+ `training.h`):

- **Um só cérebro, sem modelo separado.** O treino atualiza as
  mesmas redes que respondem no chat — lexical, semântica,
  autorregressiva e associações — e o que o cérebro aprende
  conversando alimenta o mesmo cérebro. Não há cópia separada nem
  modelo externo (não é GGUF/Qwen/LFM). Para reutilizar o extrator
  de fatos e o iterador de frases do aprendizado autônomo,
  `learning/autonomous_learning.c` exporta as primitivas
  (`auto_extrair_fatos`, `auto_tokenizar`, `auto_associar_frase`,
  `auto_percorrer_frases_arquivo` etc.); o treino só acrescenta a
  lógica de épocas, repetição e consolidação por cima.
- **Treino em épocas.** A época 1 aprende tudo (palavras, fatos com
  confiança inicial 0.6, previsão de próxima palavra, associações,
  episódios com importância 0.5 para a consolidação não promover
  fatos vistos uma vez só). As épocas 2+ só reforçam (sem criar novo
  episódio/padrão): cada ocorrência extra de um fato soma +0.10 de
  confiança (teto 0.95), cada par palavra→próxima e cada associação
  ganham contagem/força. Frases já conhecidas (achadas na memória
  episódica) vão direto para o caminho de reforço.
- **Medida de progresso por época.** O treino mede o acerto da
  previsão da próxima palavra (top-1 do módulo autorregressivo)
  numa amostra determinística de até 200 bigramas do próprio corpus
  (`train_avaliar`), antes do treino e ao fim de cada época. O
  acerto salta da base para a época 1 e se mantém; a confiança média
  dos fatos cresce a cada época — as duas evoluções estão no
  relatório final.
- **Consolidação.** No fim de cada época, `treino_fim_epoca` roda a
  consolidação existente (`memory/consolidation.c`) e o reforço por
  repetição. O que foi consolidado aparece nas respostas e sobrevive
  a `/salvar` + `--carregar`. Correção junto: `consolidation.c`
  agora limpa o prefixo "Aprendeu: " e o artigo do sujeito, para
  não criar fatos-lixo como ("Aprendeu: A capital da França", é,
  "paris").
- **Treino em etapas (para o telefone).** O arquivo é processado em
  lotes de N frases por etapa (`frases_por_etapa`, padrão 200), com
  checkpoint + estado salvos entre as etapas. Dá para parar (Ctrl+C,
  `max_etapas` ou limite) e continuar depois com `/retomar <dir>`
  sem recomeçar do zero: o estado guarda época, frase, tabela de
  repetição de fatos, pares palavra→próxima e associações — o
  checkpoint do cérebro **não** salva esses dois últimos, então eles
  são restaurados do `estado.txt` com semântica de máximo (nunca
  diminuem o que já existe). Novas APIs de suporte:
  `autoreg_restore_pair`, `assoc_restore`,
  `semmem_fact_confidence` / `semmem_reinforce_fact`,
  `brain_plasticidade` e `brain_distmem_store_text`. O salvamento é
  checkpoint-primeiro e estado-depois (arquivo temporário + rename);
  se o treino já estiver concluído, o cérebro avisa e não re-treina.
  Testado: parar no meio e retomar dá **o mesmo resultado** que
  treinar direto (mesmo vocabulário, fatos, pares, associações e
  confiança).
- **Limites.** Respeita neurônios, sinapses, RAM, permissão de
  aprendizado e energia (pausa abaixo de 0.05, com aviso de
  conversar para recuperar); treina em lotes de 50 frases (tick +
  plasticidade Hebbiana + gasto de energia a cada lote). Se um
  limite for atingido, pausa com o estado salvo e o motivo.
- **Relatório.** Ao final: épocas, frases processadas, palavras
  novas, fatos novos (fracos/fortes), fatos consolidados,
  associações novas/reforçadas, evolução do acerto e da confiança
  média por época, energia e estado.
- **Teste real com o binário** (`data/corpus_treino_exemplo.txt`,
  18 frases, "a capital da França é Paris" 5 vezes): antes do
  treino, "qual é a capital da frança?" → "Não sei responder isso
  ainda, Senhor."; depois de 3 épocas (54 frases), previsão
  1% → 70% → 71% → 71%, confiança média 0.90 (base, lições
  iniciais) → 0.73 → 0.79 → 0.85, 25 palavras novas, 12 fatos
  novos, 22 consolidados, 12 associações novas e 57 reforçadas — e
  o cérebro responde "capital é paris". O mesmo resultado foi
  obtido treinando em etapas de 3 frases com retomadas.
- Testes: `tests/test_training.c` — **45/45** (épocas reforçam
  repetidos, consolidação promove fato repetido, progresso não piora,
  etapas = direto, limites, arquivo inexistente, antes/depois,
  salva/carrega).

## O que é simulação simplificada (honestidade técnica)

- Neurônios de estado contínuo (tanh); sem spiking neurons.
- Pensamento interno é avaliação/associação computacional, não
  consciência.
- Linguagem aprendida de exemplos pequenos e regras simples; sem
  fluência geral de um modelo de linguagem grande.
- Aprendizado em segundo plano existe como motor com thread, mas o
  chat usa o modo enfileirado (a thread não compete com o diálogo).
