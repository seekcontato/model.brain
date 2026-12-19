# MELHORIAS — Cérebro Neural Artificial

Registro do que foi implementado por etapa do plano de referência v1.0
([`../PLANO.md`](../PLANO.md)), com os números de testes. Versão 1.2.0.

## Resumo

- Linguagem: **C11**, só biblioteca padrão + Pthreads.
- Compilação: `make` com `-std=c11 -Wall -Wextra -O2` — **0 erros, 0 warnings**.
- Testes: **3.646/3.646 passaram** (`make all && make test`): entrada 9, neurônios 152, linguagem 279, memória 279, aprendizado 202, integração 849, autônomo 453, treino 97, armazenamento neural 996, respostas 110, geração 78, autorregressão 108 e dataset conversacional 34; zero warnings.
- A versão de 24 exemplos foi publicada no `main` em `c3e766758bd3aa36d45bfde771b68e4f402637a3`; a expansão para 96 exemplos está no `main` em `48651ad22d25ea9cfae67b8df2e458a8a2ce6275`. A melhoria descrita abaixo permanece local, sem commit/push.

## Continuidade conversacional para entradas desconhecidas

- No CLI, “bem sei lá” e “cerebro” antes terminavam em “Não sei responder”. Agora `bem sei lá` é tratado como uma resposta leve da intenção `idle_nothing` do dataset; uma palavra isolada desconhecida recebe um convite para explicar o que a pessoa quer saber/comentar, e formulações maiores sem correspondência recebem um pedido de reformulação ou contexto. Esses fallbacks conversacionais não criam fatos semânticos nem lacunas; entrada vazia continua sem resposta.
- Perguntas factuais desconhecidas seguem um caminho separado: o diálogo tenta recuperar evidência relevante e recusa com informação insuficiente quando não encontra suporte, sem usar a geração autorregressiva para completar um fato. A regressão “o que o gato come?” confirma a recusa apesar de episódios laterais sobre o gato dormir no sofá e o cachorro comer ração, tanto antes quanto depois de recarregar o checkpoint.
- O pedido de sugestão “o que comer?” permanece fora do bloqueio factual. Com a experiência pertinente “Quero comer arroz e feijão.”, a regressão e o smoke test CLI respondem “Comer arroz e feijão.”; sem contexto aprendido relevante, o diálogo pede esclarecimento em vez de adivinhar.
- `test_respostas` cobre a formulação longa desconhecida e o fallback genérico para “bem sei lá”/“cerebro”; `test_dialogue_dataset` cobre o mapeamento de “bem sei lá” para a intenção conversacional sem criar fatos. `test_geracao` e `test_autoregressivo` verificam as recusas factuais sem evidência.
- Smoke test do CLI com o dataset de 96 exemplos confirmou as respostas de conversa, a recusa para “qual é a capital de Zentoria?” e a sugestão com contexto aprendido. `make all && make test`: **3.646/3.646**, sem falhas ou warnings; `git diff --check` limpo.

## Limites de sequência no treino autoregressivo

- `autoreg_train_text` tokenizava o texto inteiro depois de remover pontuação,
  permitindo bigramas/trigramas falsos entre o fim de uma frase e o começo da
  seguinte. A mesma função também é usada ao reconstruir o preditor de
  checkpoints a partir das experiências.
- O treino agora separa as sequências por `.`, `!`, `?`, `;` e quebras de linha
  LF/CR; aprende bigramas e trigramas dentro de cada segmento e não cria arestas
  entre segmentos. A tokenização das sementes e o fluxo de seleção de respostas
  não foram alterados.
- `test_autoregressivo` verifica que transições internas continuam disponíveis
  e que ponto, interrogação, ponto e vírgula e newline não produzem transições
  cruzadas; passou **108/108**. `make all && make test` passou **3.599/3.599**,
  sem falhas ou warnings; `git diff --check` limpo.
- Treino real do preditor via `--treinar` com `data/fatos_mundo.txt`, 3 épocas e
  lotes de 200: **121 frases por época, 363 processadas**. O CLI mediu a previsão
  da próxima palavra em **0% antes → 47% → 48% → 48%**. O checkpoint
  `build/autoregressive_train_fatos_mundo/checkpoint` foi recarregado; contém
  272 registros de bigrama e 276 de trigrama. Na verificação pós-carga com
  amostra de 200, a previsão top-1 foi 47%.
- Reprodução: `./build/cerebro --treinar data/fatos_mundo.txt 3 200
  build/autoregressive_train_fatos_mundo` (em `cerebro_artificial`).

## Auditoria de fronteiras de alias e consultas de capital

- Probes reproduziram falsos positivos quando a forma exata falhava e a pergunta
  caía na recuperação genérica: “capital dos Estados Unidos extra?” recuperava
  um fato sobre o país, “capital do Japão extra?” respondia Tóquio e “capital de
  Brasil novo?” respondia Brasília.
- Uma regressão adicional reproduziu que `qual capital dos EUA?`, forma não
  suportada pelo template sem artigo, escapava para o fluxo genérico. A proteção
  reconhece `dos/das` apenas para recusar essa quase correspondência; a gramática
  que pode responder continua limitada a `de/do/da` nesse template.
- `extrair_pais_pergunta_capital` agora exige, em todos os templates, um único
  `?` final e rejeita pontuação ASCII adicional no corpo. Uma consulta quase
  correspondente com entidade conhecida, prefixo/sufixo, modificador, pontuação
  inválida ou palavra fixa com acento alterado é recusada em vez de cair no
  fallback factual; perguntas não relacionadas ao template preservam o fluxo
  normal.
- O resolver continua usando nomes/aliases exatos: `EUAx`, `EUA-extra`, `EÚA`,
  `Estados Unidosx`, `Franca` e `Japao` não resolvem como EUA, Estados Unidos,
  França ou Japão. Caixa é ignorada e a equivalência NFC/NFD Latin-1 limitada é
  mantida (`França` decomposta responde Paris); acentos não são removidos para
  resolver entidades.
- Regressões verificam respostas positivas para caixa mista/alta e NFC/NFD, e
  recusas para prefixos, sufixos, país composto com tokens extras, acentos
  alterados nas palavras fixas e nomes de entidade, pontuação interna/repetida e
  texto depois do `?`.
- `make all && make test`: **3.566/3.566**, incluindo integração **825/825**,
  sem falhas ou warnings; `git diff --check` limpo.

## Equivalência do treino direto e retomado em corpus tipado

- `test_training` compara duas épocas de treino direto com treino interrompido
  após uma etapa e retomado com um cérebro novo a cada chamada. A fixture tem
  Estados Unidos/Country, EUA como alias explícito `sigla de`, Washington/City e
  duas capitais City conflitantes para o Japão.
- Depois de recarregar os dois checkpoints, tipos, alias e confiança dos fatos
  de capital coincidem. Ambos respondem exatamente “A capital dos Estados Unidos
  é Washington.”; EUA continua `Unknown`, Córdoba permanece `Unknown` e a
  consulta de Córdoba é recusada. Para o Japão, ambos recusam escolher entre
  Tóquio e Osaka.
- O smoke test da CLI executou `--treinar` até a pausa, completou com
  `--retomar`, recarregou os checkpoints com `--carregar` e comparou as respostas:
  saída idêntica para Washington, Córdoba e a ambiguidade do Japão. Não houve
  divergência de produção; a mudança é cobertura e documentação.
- `make all && make test`: **3.476/3.476**, incluindo treino **97/97**, sem
  falhas ou warnings; `git diff --check` limpo.

## Auditoria do fluxo `/treinar` e `--treinar`

- `main.c` encaminha tanto o comando de chat `/treinar` quanto a opção CLI
  `--treinar` para `train_treinar`. A nova regressão treina as 121 frases do
  `data/fatos_mundo.txt` e compara a consulta com `/ler` (`auto_learn_file`).
- O checkpoint recarregado preserva `Estados Unidos` como `Country`,
  `Washington` como `City` e a relação direcional explícita `EUA sigla de
  Estados Unidos`; `EUA` continua `Unknown`. “capital dos EUA?” retorna
  exatamente “A capital dos Estados Unidos é Washington.”, como em `/ler`.
  `Córdoba` permanece `Unknown` e a pergunta sobre sua capital falha fechado.
- Uma segunda regressão treina duas capitais City para o Japão, recarrega o
  checkpoint e confirma que a resposta indica ambiguidade sem escolher Tóquio
  nem Osaka. Smoke tests do CLI real em `--treinar` confirmaram a resposta do
  corpus padrão, a recusa de Córdoba e a recusa da ambiguidade.
- `make all && make test`: **3.460/3.460**, incluindo integração **735/735**,
  autônomo **453/453** e treino **81/81**, sem falhas ou warnings;
  `git diff --check` limpo.

## Fluxo `--auto` com o corpus padrão e checkpoint

- `main.c` encaminha `--auto` para `auto_learn_folder`; `--ler` usa
  `auto_learn_file`. A nova regressão cria uma pasta temporária contendo
  somente uma cópia de `data/fatos_mundo.txt`, confirma que um arquivo/121
  frases foram lidos e compara a resposta com a rota de arquivo.
- Comparando com a rota `--ler`, país/cidade/alias conservam os mesmos tipos e
  relação explícita. Após recarregar o checkpoint, `Estados Unidos` continua
  `Country`, `Washington` continua `City`, `EUA` segue `Unknown`; `capital dos
  EUA?` responde exatamente “A capital dos Estados Unidos é Washington.”.
  “qual a capital de Córdoba?” continua sem resposta nas duas rotas.
- Smoke test do CLI real confirmou o mesmo resultado com `--auto`, seguido de
  `--carregar`; Córdoba foi recusada sem inventar uma capital.
- `make all && make test`: **3.439/3.439**, incluindo integração **735/735** e
  autônomo **453/453**, sem falhas ou warnings; `git diff --check` limpo.

## Pergunta elíptica de capital

- A reprodução no CLI confirmou que `capital do Japão?`, `capital da França?`
  e `capital de Portugal?` caíam no gerador genérico; a forma `capital dos
  Estados Unidos?` também não consultava a capital correta.
- `dialogue.c` agora reconhece somente o padrão elíptico exato
  `capital de/do/da/dos/das X?`, com X de uma ou duas palavras e um único `?`
  final. A consulta passa pelas mesmas verificações de Country explícito,
  candidato City explícito, evidência factual de capital e ambiguidade das
  formas iniciadas por “qual”. `knowledge_gap.c` atribui City esperado e
  contexto Country a essas perguntas. Naquela etapa, os modificadores ainda
  passavam pelo fluxo genérico; a auditoria de fronteiras no topo deste registro
  acrescenta a recusa conservadora para impedir falsos positivos.
- `test_brain` cobre respostas com fatos explícitos para as cinco contrações,
  lacunas City+Country, ausência de Country ou de fato de capital, candidato
  sem evidência City, contexto tipado apenas como City, dois candidatos
  conflitantes e, após a auditoria de fronteiras, recusa para modificadores,
  sufixos, pontuação extra e ausência de interrogação.
- Smoke test com o CLI real e `data/fatos_mundo.txt`: “capital do Japão?”
  respondeu “A capital do Japão é Tóquio.”; França, Portugal e Estados Unidos
  também responderam com Paris, Lisboa e Washington. Filipinas/Manila foi
  validada pela fixture isolada, sem acrescentar fatos ao corpus padrão.
- `make all && make test`: **3.408/3.408**, incluindo integração **735/735**,
  sem falhas ou warnings.

## Alias explícito de país

- `auto_extrair_fatos` reconhece somente a forma afirmativa estrita `X é sigla de Y`, com alias de um token e destino de um ou dois tokens. Ela gera `(X, sigla de, Y)` com tipo `Unknown`; `brain_learn_text` não cria junto uma aresta genérica `X é ...`. Perguntas, negações, formas indiretas e a variante com artigo não criam alias.
- A relação é direcional, não transitiva e não atribui Country ao alias. A consulta de capital aceita apenas um destino explícito Country, em um salto; destino ambíguo, desconhecido/não-Country, cadeia, ciclo ou tipo conflitante falham fechado. A resposta usa o fato canônico existente e exige que fatos de capital aprendidos sob alias e canônico concordem.
- O corpus declara `EUA é sigla de Estados Unidos.` porque o parser reconhece a frase. O alias continua `Unknown`; a capital segue vindo do fato de Estados Unidos. A relação usa o campo `relation` já persistido, sem alterar o formato; registros legados de quatro campos continuam com tipo `Unknown`.
- A reprodução via CLI com “EUA não é sigla de Estados Unidos.” e “EUA é sigla de Estados Unidos?” não criou a relação `sigla de` nos caminhos `/aprender` nem `/ler`; “qual a capital dos EUA?” foi recusada por falta do vínculo explícito. Não houve defeito de produção para corrigir.
- Regressões agora isolam as formas negativa e interrogativa no aprendizado direto e autônomo: verificam ausência da relação `sigla de` e recusa da consulta de capital. `test_brain` também cobre alvos múltiplos/Unknown/City, cadeia, ciclo, capital divergente, resposta positiva e checkpoint.
- `make all && make test`: **3.360/3.360**, sem falhas ou warnings.
- Smoke test no CLI real: `./build/cerebro --ler data/fatos_mundo.txt` leu 121 frases; “qual a capital dos EUA?” respondeu “A capital dos Estados Unidos é Washington.”. “Qual a capital de Paris?” falhou fechado porque Paris não tem declaração explícita de Country. Após `/salvar` e reinício com `--carregar`, as duas respostas foram idênticas; não houve diferença entre o teste de integração e o CLI.

## Contrações plurais nas perguntas de capital

- O smoke test reproduziu que “qual a capital dos Estados Unidos?” responde
  “A capital dos Estados Unidos é Washington.” com Country, City e fato explícitos
  do corpus padrão; essa consulta não caía no gerador genérico. “EUA” não tem tipo,
  alias ou fato explícito no corpus e, corretamente, não recebe resposta por
  inferência da sigla. Uma fixture isolada confirma que a forma responde quando
  Country, City e o fato de capital para “EUA” são ensinados explicitamente.
- “Qual a capital das Filipinas?” também responde Manila quando uma fixture ensina
  explicitamente Filipinas como Country, Manila como City e o fato correspondente.
  Filipinas não foi adicionada ao corpus padrão.
- A falha reproduzida estava nos sufixos: “qual a capital dos Estados Unidos
  mesmo?” era absorvida como um nome composto desconhecido e disparava uma recusa
  especializada. `dialogue.c` limita todos os templates a contextos de uma ou
  duas palavras e aplica o teste de sufixo também às formas com artigo; frases
  como “para você?” agora são recusadas quando quase correspondem a um template,
  conforme a auditoria de fronteiras no topo. `knowledge_gap.c` já aceitava
  `dos/das` e limitava o contexto a uma ou duas palavras, portanto não precisou de
  mudança.
- `test_brain` cobre o fechamento da lacuna e a resposta do corpus com “dos”, a
  forma “das” com evidência explícita, “EUA” sem alias (fail-closed) e com fatos
  explícitos, além de sufixos para nomes compostos e de uma palavra.
- `make all && make test`: **3.288/3.288**, sem falhas ou warnings.

## Country explícito no contexto de perguntas estritas sobre capital

- A reprodução confirmou que, após aprender “Tóquio é uma cidade” e “A capital
  de Paris é Tóquio”, o diálogo respondia Tóquio à pergunta estrita sobre a
  capital de Paris. O contexto consultado não tinha tipo Country.
- As formas estritas longa (“qual é a capital de/do/da/dos/das X?”), curta
  (“qual a capital de/do/da/dos/das X?”) e a forma exata sem artigo antes de
  capital (“qual capital de/do/da X?”, com X em uma ou duas palavras) exigem tipo
  Country explícito para X e associação factual não ambígua a um candidato City.
  Sem esses tipos, a pergunta reconhecida não cai no recuperador genérico.
- Fatos históricos de quatro campos continuam carregando o sujeito como
  `Unknown`. Testes verificam o fail-closed quando o Country ou o candidato City
  vem de registro legado; nenhum tipo é inferido pelo nome ou pelo fato de
  capital. Paris tipada como City não pode ser o país consultado, e a frase
  “A capital de Paris é Tóquio” não produz resposta.
- O corpus padrão declara explicitamente Country para os onze países já
  existentes, antes dos fatos de capital; as declarações City e capitais
  existentes foram mantidas. `test_brain`, `test_autonomous`, `test_training`,
  `test_respostas`, `test_geracao` e `test_autoregressivo` cobrem aprendizado,
  fechamento de lacuna, respostas positivas/negativas e checkpoint.
- A forma sem artigo continua limitada a de/do/da e contextos de uma ou duas
  palavras. Sufixos após entidades tipadas (“qual capital do Japão mesmo?” e
  “qual capital de Paris mesmo?”) e modificadores (“qual capital do Japão para
  você?”) agora são recusados sem recuperação genérica; perguntas sem relação
  com o template continuam no fluxo normal. Regressões cobrem respostas
  positivas, contexto sem Country, sujeito City, candidato sem tipo City,
  conflito e perguntas fora do template.
- `make all && make test`: **3.251/3.251**, sem falhas ou warnings; `git diff
  --check` aprovado.

## Resposta natural para capital tipada única

- Para os templates estritos “qual é a capital de/do/da/dos/das X?”, “qual a
  capital de/do/da/dos/das X?” e “qual capital de/do/da X?”, uma única associação
  aprendida na mesma frase com X explicitamente Country e candidato
  explicitamente City responde usando a frase original do fato de capital. A
  resposta preserva a grafia do nome, recebe pontuação final quando necessário
  e não repete a declaração de tipo, por exemplo: “A capital da Argentina é
  Buenos Aires.”
- Dois candidatos City distintos continuam produzindo a resposta de conflito,
  sem escolher um. Os testes da variante sem artigo exercitam as preposições
  de/do/da e confirmam que ela aplica as mesmas exigências de Country, City e
  evidência.
- `test_brain` verifica a frase exata e a ausência de “cidade” para Japão antes
  e depois do checkpoint; também cobre Paris e Buenos Aires após `/ler` e reload.
  Os testes de conflito continuam cobrindo duas ordens de aprendizado e seus
  reloads.
- Um smoke test no CLI confirmou que, após a lacuna argentina ser aberta, `/ler`
  responde “A capital da Argentina é Buenos Aires.” e a mesma resposta permanece
  após salvar e carregar o checkpoint.
- `make all && make test`: **3.102/3.102** (integração **493/493**, autônomo
  **362/362**), sem falhas ou warnings.

## Declaração explícita bare com duas palavras

- O parser textual aceita agora um sujeito bare de exatamente dois tokens
  imediatamente antes do conector `é`, apenas quando a frase termina numa forma
  explícita reconhecida de tipo (`é uma cidade`/`é cidade` ou `é um país`/`é
  país`). O tipo pertence à entidade inteira, sem usar capitalização, lista de
  nomes ou tipagem individual dos tokens.
- A gramática rejeita artigo ou contração como parte do sujeito. “Dizem que
  Buenos Aires é uma cidade” e “O Buenos Aires é uma cidade” não atribuem tipo;
  “O Rio de Janeiro é uma cidade” também permanece fora desse padrão. Nomes
  desconhecidos capitalizados sem uma declaração explícita continuam `Unknown`.
- O corpus agora declara “Buenos Aires é uma cidade.” imediatamente antes do
  fato sobre a capital da Argentina. `test_autonomous` verifica o positivo para
  `Buenos Aires` como entidade completa, mantém `Buenos` e `Aires` sem tipo e
  cobre as formas indiretas, com artigo e sem objeto/tipo explícito.
- `test_brain` registra a lacuna da capital argentina, aprende o corpus pelo
  caminho de `auto_learn_file` usado por `/ler`, confirma que a lacuna fecha e
  que Argentina resolve para Buenos Aires após salvar/recarregar. O tipo City
  permanece somente em Buenos Aires; Córdoba e os tokens separados ficam
  `Unknown`.
- No smoke test do CLI, a pergunta anterior a `/ler` abriu uma lacuna; a leitura
  resolveu uma lacuna. A pergunta retornou Buenos Aires antes e depois do reload,
  embora a formulação observada tenha sido “Argentina é buenos aires é uma
  cidade.”
- `make all && make test`: **3.094/3.094** (integração **485/485**, autônomo
  **362/362**), sem falhas ou warnings.

## Ambiguidade entre capitais com cidades explicitamente tipadas

- Foi reproduzida uma escolha dependente da ordem: com Tóquio e Osaka ambas
  explicitamente City e ensinadas como capital do Japão, o diálogo respondeu
  Tóquio; invertendo a ordem das duas frases, respondeu Osaka.
- `dialogue.c` agora aplica uma regra conservadora ao template estrito de pergunta
  de capital. Só associa candidatos quando uma mesma frase aprendida expressa
  “capital de X é Y” e Y tem tipo City explícito. Dois nomes distintos para o
  mesmo país produzem uma resposta explícita de conflito, sem escolher um deles;
  a pergunta continua como lacuna aberta. Repetições do mesmo candidato não criam
  conflito, e a resposta normal permanece quando existe apenas um candidato.
- `test_brain` salva e recarrega checkpoints separados para as duas ordens de
  aprendizado conflitante e para o candidato único. Após reload, confirma os
  tipos City e os fatos de capital preservados; a resposta continua ambígua em
  ambas as ordens, enquanto o checkpoint de candidato único ainda responde
  Tóquio. Não foi reproduzida perda de tipo ou fato.
- Perguntas e declarações fora desse template estrito continuam no fluxo usual.
- `make all && make test`: **3.030/3.030** (integração **436/436**), sem falhas
  ou warnings; `git diff --check` aprovado.

## Corpus padrão: capitais explicitamente tipadas

- O corpus continha 11 fatos de capital, mas só Tóquio tinha declaração explícita
  de cidade. Foram acrescentadas declarações `X é uma cidade` para Brasília,
  Paris, Berlim, Lisboa, Madri, Roma, Washington, Pequim e Moscou, antes dos
  respectivos fatos de capital. Não foram adicionados países nem capitais; a
  declaração existente de Tóquio foi mantida.
- `test_brain` usa `auto_learn_file`, o mesmo caminho de aprendizado do comando
  `/ler`: as dez cidades (incluindo Tóquio) recebem `City`, a lacuna da França
  fecha e o diálogo responde Paris. Após salvar e recarregar, os tipos persistem
  e a resposta continua disponível. Buenos Aires e Córdoba permanecem `Unknown`;
  a lacuna da Argentina não fecha sem tipo explícito.
- Um smoke test do chat executou `/ler data/fatos_mundo.txt`, consultou a capital
  da França, salvou e recarregou o checkpoint; respondeu “Capital da frança é
  paris.” antes e depois da recarga.
- Buenos Aires ficou sem declaração adicionada: o parser estrito tipa nomes de
  uma palavra e o padrão explícito `X de Y`, mas não nomes bare de duas palavras.
  A extensão dessa gramática ficou fora desta etapa, preservando a regra de não
  inferir tipo por nome.
- `make all && make test`: **3.071/3.071** (integração **477/477**), sem falhas
  ou warnings; `git diff --check` aprovado.

## Integração de aprendizado tipado, checkpoint e resposta

- A cobertura anterior estava dividida: o teste de checkpoint verificava tipo
  explícito e legado `Unknown`, enquanto o teste autônomo verificava que “antiga”
  não fecha uma pergunta cuja resposta esperada é City. Nenhum unia aprendizado,
  persistência e resposta conversacional após recarga.
- `test_brain` agora registra “qual é a capital do Japão?”, aprende explicitamente
  que Tóquio é uma cidade, confirma que “A capital do Japão é antiga” não fecha a
  lacuna, aprende “A capital do Japão é Tóquio”, salva e recarrega o checkpoint e
  verifica que o diálogo responde com Tóquio e que o tipo City persistiu.
- A mesma regressão regrava o fato como linha histórica de quatro campos e
  recarrega o checkpoint: Tóquio permanece `Unknown`, e o contexto coincidente
  “A capital do Japão é Tóquio” não fecha a lacuna sem tipo explícito. Não foi
  reproduzido defeito de produção; a mudança desta etapa é cobertura de teste.
- `make all && make test`: **3.000/3.000**, sem falhas ou warnings;
  `git diff --check` aprovado.

## Auditoria de caixa e formas NFC/NFD em declarações tipadas

- Foram reproduzidas as falhas anteriores de caixa (`Évora É uma cidade`,
  `Ávila` consultada como `ávila`, `Índia é um PAÍS`) e a diferença entre formas
  compostas/decompostas: `é` não correspondia a `e` + U+0301, nem `Índia` a
  `I` + U+0301 + `ndia`.
- A comparação temporária dobra caixa ASCII/Latin-1 e compõe apenas pares
  canônicos explícitos cujo resultado é uma letra Latin-1: letras com U+0300,
  U+0301, U+0302, U+0303, U+0308, U+030A ou U+0327 mapeadas em
  `utf8_simple_compose_latin1`. Isso cobre os pares enumerados em
  `test_language.c`; não reordena marcas, não implementa NFC/NFD geral nem
  casefold Unicode completo. Sequências inválidas conservam seus bytes na chave.
- A equivalência só é usada para comparação: conector e rótulos explícitos,
  validação da API tipada, consulta de entidade e sujeito/relação em
  `semmem_query`. Os campos originais não são regravados: a memória guarda tanto
  `e` + U+0301 quanto `é` exatamente na forma recebida. Os rótulos continuam
  restritos a `cidade`, `uma cidade`, `país` e `um país`, sem inferência por nome
  ou morfologia.
- `test_language` verifica os 27 pares nos dois sentidos, caixa mista, chave
  temporária sem mutar a entrada, acentos distintos, ordem de marcas e um par
  fora da tabela. `test_memory` e `test_autonomous` cobrem inserção tipada,
  aprendizado e consulta entre formas NFC/NFD, além da preservação dos bytes.
  `make all && make test`: **2.821/2.821**, sem falhas ou warnings.

## Auditoria dos limites do helper UTF-8

- A regressão reproduziu um falso positivo na normalização de entidades: o fato
  tipado com sujeito de 63 bytes também era aceito por `semmem_entity_type` e
  `semmem_entails` quando a consulta tinha o mesmo prefixo seguido de `x`.
  `semmem_query`, que compara os campos completos, já rejeitava essa consulta.
- `utf8_casefold_copy_checked` agora informa se a chave inteira foi copiada;
  se faltar espaço para qualquer code point ou para o terminador, apaga o
  prefixo temporário e falha. `normalizar_entidade` propaga essa falha, então
  tipo retorna `Unknown` e inferência não compara chaves truncadas. O auxiliar
  legado de comprimento também deixa a saída vazia em falha.
- `test_language` cobre comparações de 4.096 bytes, equivalência de caixa e
  diferença no fim de uma entrada longa, bytes inválidos e sequências UTF-8
  truncadas de dois, três e quatro bytes. Testes de cópia verificam limites
  exatos para ASCII, code point multibyte, composição limitada e capacidade
  zero, incluindo falha depois de um prefixo que deixa a saída vazia. Entradas de
  comparação, cópia e campos persistidos da memória permanecem intactos.
- Os testes focados passaram sob ASan/UBSan: linguagem **279/279** e memória
  **178/178**, sem relatos dos sanitizadores. `make all && make test` passou
  **2.876/2.876**, sem falhas ou warnings.

## Auditoria de UTF-8 inválido/truncado na memória semântica

- Não foi reproduzida colisão falsa nem erro de memória em
  `semmem_entity_type` ou `semmem_entails`. Probes e regressões cobrem sujeitos
  inválidos/truncados para tipagem e sujeito, objeto e relação para inferência:
  byte inválido (`FF`) e prefixos truncados de sequências de dois, três e quatro
  bytes. A mesma sequência malformada armazenada pode corresponder ao tipo/fato;
  sequências diferentes, continuações alternativas e o code point válido que
  completa o mesmo prefixo não correspondem. `FF` não colide com U+FFFD.
- As APIs não validam UTF-8: a memória aceita esses bytes como parte de strings C
  terminadas em NUL e a comparação conserva bytes malformados literalmente. A
  normalização de caixa ASCII continua aplicada ao restante da chave, portanto
  `X` e `x` com o mesmo sufixo inválido ainda correspondem intencionalmente. Isso
  não é validação geral nem normalização Unicode.
- As regressões verificam que argumentos e campos persistidos não mudam.
  `test_memory` passou **279/279** sob ASan/UBSan, sem relatos de memória
  inválida ou comportamento indefinido. `make all && make test` passou
  **2.977/2.977**, sem falhas ou warnings.

## Auditoria de atribuição textual de tipos

- Foram reproduzidos dois falsos positivos. O leitor descartava `?`, permitindo
  que uma pergunta como “Paris é uma cidade?” chegasse ao aprendizado como
  afirmação; e o extrator usava apenas o primeiro token do sujeito, podendo
  atribuir City a “dizem” em “Dizem que Paris é uma cidade” ou a “capital” em
  “A capital de Roma é uma cidade”.
- O leitor agora preserva a interrogação. Perguntas continuam analisáveis pelo
  diálogo, mas não recebem tipo nem podem fechar lacunas, inclusive no treino.
  A tipagem exige uma forma reconhecida do sujeito: o padrão simples anterior e
  a extensão estrutural estrita `X de Y` descrita abaixo. Outras formas
  compostas continuam sem tipo no caminho textual conservador.
- Declarações exatas e afirmativas reconhecidas: `é cidade`/`é uma cidade`
  atribuem City; `é país`/`é um país` atribuem Country. Capitalização do nome,
  morfologia, contexto de outra frase, negação e objetos como “cidade antiga”
  não promovem tipo. Caixa ASCII/Latin-1 e os pares canônicos mapeados são
  equivalentes apenas na comparação; formas fora dessa tabela podem continuar
  Unknown. Não há normalização ou casefold Unicode geral.
  Tipos incompatíveis de declarações positivas do mesmo sujeito resultam em
  Unknown.
- A API da memória e a carga de checkpoint agora rejeitam metadado tipado se
  relação e objeto não corresponderem a uma dessas declarações explícitas.
  Checkpoints de quatro campos continuam Unknown; City/Country e conflitos
  válidos persistem no round-trip. A negação não apaga um tipo positivo já
  aprendido, pois a memória ainda não representa proveniência/polaridade de
  conflitos negativos.
- Regressões em `test_autonomous`, `test_training`, `test_memory` e `test_brain`
  cobrem perguntas, negação, sujeitos compostos, capitalização, morfologia,
  contexto na mesma frase, conflito City/Country, rejeição de tipo incoerente no checkpoint,
  round-trip e legado. `make all && make test`: **2.683/2.683**, status 0 e sem
  warnings; `git diff --check` aprovado.

## Sujeito composto em declaração explícita

- O caminho textual aceita somente o sujeito bare de três tokens `X de Y`
  quando a frase também contém o conector `é` e um objeto exato reconhecido
  (“uma cidade”/“cidade” ou “um país”/“país”). Em “Rio de Janeiro é uma
  cidade”, o tipo City pertence a `rio de janeiro`, não a `rio` nem a `janeiro`.
- A regra usa apenas a estrutura escrita e a declaração explícita: não consulta
  lista de cidades/países, capitalização ou morfologia. “Zelvar de Qunor é
  antiga” fica Unknown; a mesma entidade só passa a Country depois de “Zelvar
  de Qunor é um país”. Os dois segmentos continuam Unknown.
- Nesse padrão tipado, `de` é consumido como parte do sujeito e não gera o
  subfato concorrente `(rio, de, janeiro)`. `brain_learn_text` também deixa de
  salvar pelo extrator genérico o primeiro token como se fosse o sujeito
  (`rio é uma cidade`). Já “A capital da França é Paris” preserva a extração
  contextual de `(capital, de, frança)`.
- O limite é deliberado: “Dizem que Paris é uma cidade” não tipa `dizem` nem
  `Paris`; “A capital de Roma é uma cidade”, com artigo, continua Unknown; e
  nomes sem o padrão exato, como “Nova York”, ou com artigo inicial, como “O
  Rio de Janeiro”, ainda não recebem tipo. Interrogações mantêm o sujeito
  composto para consulta, mas o tipo fica Unknown. Ampliar esses casos exige
  análise sintática mais geral, não heurística por nome.
- `test_autonomous` cobre a extração composta, o aprendizado direto, nomes
  desconhecidos antes/depois de uma declaração explícita, segmentos sem tipo,
  pergunta, cláusula ambígua, sintagma com artigo e preservação da relação de
  capital. `make all && make test`: **2.705/2.705**, sem falhas ou warnings;
  `git diff --check` aprovado.

## Auditoria do ciclo de vida dos tipos explícitos

- A regressão de round-trip reproduziu perda de evidência: `facts.txt` gravava
  confiança com três casas decimais, então `0.0004` voltava como zero. Como
  confiança zero não conta como evidência tipada, `semmem_entity_type()` passava
  a retornar `Unknown`. A gravação agora usa `FLT_DECIMAL_DIG`, suficiente para
  reconstruir o valor `float`; o formato continua com cinco campos e aceita
  checkpoints legados de quatro.
- A memória aceitava `|`, CR e LF nos campos, embora esses caracteres não possam
  ser representados sem ambiguidade no formato atual de `facts.txt`. A API agora
  rejeita esses valores antes de inseri-los, evitando fatos que não possam ser
  salvos e carregados com segurança.
- Inserção tipada promove a mesma tripla antes `Unknown`; duplicatas via API
  antiga ou registros legados não apagam um tipo explícito, e fatos repetidos no
  checkpoint continuam deduplicados com a maior confiança. Enum inválido é
  rejeitado sem alterar a memória ativa; falha de carga mantém o estado atual.
- Reforço modifica a confiança, não o campo de tipo. Com confiança zero, o tipo
  explícito permanece armazenado mas deixa de ser evidência; se a confiança volta
  a positiva, a consulta recupera o tipo. Essa regra conservadora está documentada
  na API e coberta por teste.
- Regressões em `test_memory` e `test_brain` cobrem promoção, duplicatas, reforço
  até zero e recuperação, precisão baixa no round-trip, duplicatas mistas tipadas
  e legadas, rejeição de delimitadores, código inválido e legado `Unknown`.
  `make all && make test`: **2.638/2.638**, sem falhas ou warnings; `git diff --check`
  passou.

## Auditoria de concorrência do worker e checkpoints

- A inspeção da ordem de locks não encontrou ciclo nos caminhos internos:
  aprendizado direto usa `submission_lock → brain->lock → learning->lock`; o
  worker usa `brain->lock → learning->lock` e solta o lock da fila antes de
  esperar pelo modelo; `brain_save` para e junta o worker antes de travar o
  modelo; `brain_load` mantém o lock do modelo durante o commit.
- A superfície pública, porém, expunha `checkpoint_save/load` sem lock. Uma
  reprodução TSAN com `checkpoint_save` concorrente a `brain_tick` confirmou
  corrida: `neural_storage_save` lia um neurônio enquanto `neuron_age_tick`
  escrevia nele sob `brain->lock`.
- A busca por chamadores encontrou somente `brain_save/load` no código de
  produção; o risco estava na API exportada para consumidores diretos. O teste
  de integração agora também exerce esses chamadores públicos diretos.
- Agora as APIs públicas `checkpoint_save/load` mantêm `brain->lock` durante
  cada operação. `brain_save/load` delegam sem adquirir esse lock antes, então
  não há aquisição recursiva. `brain_save` continua parando/drenando o worker
  sob a barreira de submissão; `checkpoint_save` direto protege o snapshot,
  mas não drena experiências pendentes.
- Um teste controlado segura `brain->lock` até o worker retirar uma experiência
  da fila e bloquear antes de aplicar. O load substitui o estado e incrementa a
  geração; ao liberar o lock, o lote antigo é descartado, não cria o binding
  `fantasma` nem incrementa o contador. Uma experiência nova após o load ainda
  é aprendida.
- Outro teste usa a API pública diretamente com o worker parado: confirma uma
  experiência na fila, carrega o checkpoint e verifica que a fila fica vazia,
  sem alterar contador nem binding do destino; uma submissão posterior é
  aprendida. Portanto o descarte de pendências/lotes anteriores é intencional e
  agora está documentado em `storage/checkpoint.h`.
- Outro teste usa uma barreira de início e executa 32 aprendizados enquanto uma
  segunda thread alterna oito ciclos das APIs públicas diretas e dos wrappers de
  save/load. O produtor também executa `brain_tick`, disputando o estado; o
  worker real permanece ativo nos ciclos diretos. A integração passou **328/328**
  e repetiu dez vezes sem falhas.
- O teste de integração completo, compilado isoladamente com GCC
  `-fsanitize=thread`, passou **328/328 sem relatos do ThreadSanitizer**.
- O helper `checkpoint_load_locked`, declarado apenas em
  `storage/checkpoint_internal.h`, existe para chamadas internas/testes que já
  mantêm o lock. Não chame as APIs públicas com `brain->lock` retido; o lock é
  por instância de `Brain`, portanto não coordena processos ou instâncias
  diferentes escrevendo simultaneamente no mesmo diretório.
- `make all && make test`: **2.444/2.444 testes**, sem falhas ou warnings;
  `git diff --check` aprovado.

## Auditoria de leitura v1/v2 e limites antes da alocação

- Os leitores v1 e v2 agora comparam o tamanho restante do arquivo com o
  payload declarado antes de criar a rede. V2 exige exatamente 44 bytes por
  neurônio e 40 por sinapse; v1 calcula o payload com os tamanhos nativos das
  structs e verifica overflow. Cabeçalhos/payloads truncados, bytes extras e
  contagens acima do teto genérico ou do limite passado pelo chamador falham
  antes da alocação dos vetores.
- V2 agora faz também uma passagem completa pelos registros antes de criar a
  rede: conversões de todos os campos precisam caber nos tipos locais, e IDs
  que impediriam gerar o próximo ID são rejeitados. A validação e a carga usam
  os mesmos decodificadores; o arquivo é reposicionado e lido uma segunda vez,
  sem manter uma cópia paralela e frágil do parser.
- `checkpoint_load` calcula o orçamento global residual de neurônios e
  sinapses descontando a rede linguística e a adaptativa antigas, carrega a
  rede principal com esse saldo e o recalcula incluindo-a antes de carregar a
  adaptativa. A validação projetada soma ambas as redes novas e mantém as
  demais verificações de recursos antes do commit.
- Regressões em `test_neural_storage` cobrem cabeçalho curto, payload ausente
  com contagem válida no teto, `UINT32_MAX`, byte extra e cada prefixo
  estritamente menor que fixtures válidas v1 e v2, incluindo cortes no meio de
  campos e registros. Em `test_brain`, o loader rejeita um JSON com escape
  Unicode truncado no limite de leitura, preservando o estado ativo; o teste
  também simula ABI de 32 bits e recusa ID `2^32`. O round-trip com IDs largos
  continua ligado ao loader normal.
- `test_neural_storage` e `test_brain` passaram sob ASan e UBSan: **1.290/1.290
  verificações** sem relatos de memória inválida, vazamentos ou comportamento
  indefinido.
- `make all && make test`: **2.410/2.410 testes**, sem falhas ou warnings;
  integração **294/294** e armazenamento neural **996/996**.

## Checkpoints neurais portáveis v2

- Novas gravações de `networks.bin` e `adaptive_network.bin` usam v2: cabeçalho
  e contagens em inteiros little-endian de largura fixa, nome de 64 bytes e
  registros de neurônios/sinapses serializados campo a campo. IDs e contadores
  usam 64 bits, os campos numéricos float usam IEEE-754 binary32, e nenhum
  padding ou array bruto de struct vai para o arquivo. A gravação recusa
  conversões que perderiam dados e plataformas sem representação binary32
  compatível.
- A carga reconhece v2 e mantém a rota de leitura v1. V1 continua sendo o
  cabeçalho nativo seguido por arrays brutos de `Neuron`/`Synapse`; sem
  metadados de ABI, ele só pode ser interpretado com segurança em uma
  plataforma compatível com a que o gravou. Um arquivo v1 não permite detectar
  com certeza que os layouts diferem; a portabilidade entre ABIs vale para as
  novas gravações v2.
- `test_neural_storage` cobre bytes canônicos little-endian, round-trip de
  todos os campos de neurônios e sinapses, limites de contagem independentes e leitura
  de fixture v1 nativa. `test_respostas` e `test_autoregressivo` também passaram
  a usar fixtures v1 reais, em vez de chamar o writer atual; geração verifica
  a versão corrente 2.
- `make all && make test`: **1.447/1.447 testes**, sem falhas ou warnings.

## Aprendizado contínuo condicionado ao conteúdo

- Cada experiência passa por tokenização estrita e associa cada token a um
  neurônio lexical único por um vínculo explícito (`TokenBinding`), sem
  projeção por hash. Tokens compartilhados reutilizam o ID; tokens novos
  recebem IDs não usados, mesmo se `next_neuron_id` estiver desatualizado.
- O padrão de atividade representa os tokens da experiência e as sinapses
  direcionadas entre tokens adjacentes. Feedback positivo/negativo altera
  somente as arestas dessa experiência; conexões genéricas e não relacionadas
  não mudam. Hipóteses, previsões, interações neutras e recompensa zero não
  provocam plasticidade.
- A validação rejeita tokens/IDs duplicados, neurônios lexicais sem binding,
  sinapses com endpoints inexistentes, arestas ambíguas ou cruzadas entre
  neurônios lexicais e genéricos. UTF-8 inválido, textos acima do buffer,
  tokens acima de 127 bytes e experiências com mais de 128 tokens são
  recusados, sem truncamento nem estado parcial.
- O crescimento é pré-validado contra os limites globais de 10.000 neurônios,
  100.000 sinapses e estimativa de 512 MiB, além da permissão e do callback de
  crescimento. Alocações e aplicação têm rollback em caso de falha.
- Checkpoints novos persistem a rede em `adaptive_network.bin` e os vínculos
  em `token_bindings.txt`; carga exige o par completo e valida a associação
  antes de trocar o estado. Checkpoints antigos, sem ambos, recebem baseline
  adaptativo limpo (rede ID 9, 32 neurônios genéricos e 31 sinapses), mantendo
  compatibilidade com `networks.bin` v1. Par incompleto/ambíguo falha sem
  substituir o cérebro ativo.
- `brain_save` agora segura uma barreira de transação: bloqueia aprendizado
  direto e novas submissões, para e drena o worker, salva sob o lock do
  cérebro e só então retoma o worker. Isso fecha a janela em que uma nova
  experiência poderia entrar na fila depois da drenagem e ficar fora do
  checkpoint.
- Regressões: `test_learning` **202/202** inclui conteúdo distinto, token
  compartilhado, conexões não relacionadas intactas, `next_neuron_id`
  colidente, limites de texto/UTF-8 e submissão bloqueada pela barreira;
  `test_brain` **249/249** cobre round-trip rede+bindings, continuação após
  recarga, par incompleto/duplicado, limites globais e baseline legado.
  `make all && make test`: **1.367/1.367**, sem falhas ou warnings.

## Nome preservado no checkpoint

- `storage/checkpoint.c` agora grava o nome do cérebro como uma string JSON válida, escapando aspas, barras invertidas e caracteres de controle; a leitura decodifica escapes JSON, inclusive `\uXXXX` e pares substitutos. Nome malformado ou maior que o campo não é aceito como carga bem-sucedida.
- `tests/test_brain.c` cobre salvar e recarregar um nome com UTF-8, aspas, barra invertida, quebra de linha, tabulação e um controle codificado como `\u0001`. O teste reproduzia a truncagem antes da correção.
- `make all && make test`: **1.295/1.295 testes**, zero falhas e zero warnings; integração do cérebro **211/211**.

## Integridade da memória semântica

- `semmem_add_fact` rejeita campos vazios ou longos demais para os limites da estrutura, em vez de gravar entidades truncadas. Confianças `NaN` e infinitas também são recusadas; valores finitos fora de 0–1 são limitados antes de inserir ou atualizar fatos já existentes.
- `semmem_reinforce_fact` rejeita ajustes não finitos e mantém a confiança no intervalo 0–1, inclusive quando um reforço negativo a reduz. A expansão da matriz de fatos verifica overflow antes de alocar.
- `tests/test_memory.c` cobre limites de tamanho em sujeito, relação e objeto, confiança não finita e reforços abaixo/acima do intervalo, confirmando que entradas inválidas não alteram a contagem ou a confiança. A memória semântica passou de 89 para **114 testes**; a suíte total passou de 1.214 para **1.239 testes**.

## Confiança zero não é evidência

- Um fato mantido na memória com confiança **0** não é mais tratado como
  conhecimento: `semmem_query`, `semmem_entails` e os elos da inferência
  transitiva o ignoram. O registro permanece armazenado para poder ser
  reforçado depois; o ranking factual do diálogo também não o usa.
- `tests/test_memory.c` cobre consulta exata e inferência com elo de
  confiança zero; `tests/test_respostas.c` verifica que o diálogo admite
  não saber em vez de afirmar o fato. A memória passou a **119 testes**,
  respostas a **92**, e a suíte completa a **1.277/1.277**, sem warnings.

## Lacunas exigem correspondência completa

- A resolução de lacunas não aceita mais um único termo genérico em comum
  entre a pergunta e o fato. Todas as palavras-chave da pergunta precisam
  aparecer no sujeito e/ou objeto do mesmo fato antes de concluir a
  intenção de aprendizado. A checagem agora preserva também a ordem lexical.
- `tests/test_autonomous.c` verifica o caso concreto: aprender a capital da
  França mantém aberta a pergunta sobre a capital do Japão; aprender depois
  o fato do Japão resolve a lacuna e permite responder. O módulo autônomo
  passou a **144 testes**; `make all && make test` passou com **1.290/1.290**
  e zero warnings.
- Auditoria posterior reproduziu fechamentos falsos para a pergunta da capital
  do Japão com “O Japão é uma capital”, “O Japão não é uma capital” e “A capital
  do Japão não é Tóquio”. A ordem das palavras agora rejeita a relação invertida;
  as rotinas de fechamento de lacunas no aprendizado autônomo e no treino
  ignoram conservadoramente frases com marcadores de negação; tokens acima de
  63 bytes deixam de ser truncados para comparação, evitando colisões por
  prefixo. Regressões cobrem casos negativos, ordem invertida, resposta
  positiva, prefixo longo e o caminho de treino.
- A limitação reproduzida foi corrigida com tipos explícitos e sem classificador
  heurístico: `Fact` armazena `subject_type` (`Unknown` por padrão; atualmente
  `City`), e `AutoFato` marca `City` somente para uma declaração literal como
  “Tóquio é uma cidade” ou “Tóquio é cidade”. O acesso histórico
  `semmem_add_fact` continua criando fatos `Unknown`; uma declaração explícita
  pode tipar o fato correspondente sem que uma inserção desconhecida apague o
  tipo já aprendido.
- O parser de `KnowledgeGap` reconhece somente “qual é a capital de/do/da/dos/das
  [nome]?” como resposta esperada `City`. Variações fora desse template ficam
  `Unknown`. O matcher lexical anterior ignora lacunas tipadas; o novo caminho
  exige os fatos `(capital, de, país)` e `(capital, é, candidato)` com o mesmo
  sujeito, ambos extraídos da mesma frase, e consulta o tipo explícito do
  candidato. Assim “Tóquio” resolve quando conhecido como cidade; “antiga” e
  candidatos sem tipo não resolvem. Frases distintas não são combinadas.
- Novos `facts.txt` gravam o código do tipo como quinto campo. A leitura aceita
  tanto os registros atuais de cinco campos quanto os arquivos legados de quatro;
  campo ausente vira `Unknown`, sem promover fatos antigos por nome, objeto ou
  conteúdo de episódios. Códigos tipados inválidos são rejeitados. A base agora
  declara explicitamente “Tóquio é uma cidade” antes do fato de capital do Japão.
- `test_autonomous` cobre o template City, “antiga”, fatos em frases separadas e
  a resposta positiva tipada; `test_brain` cobre round-trip de City e a carga de
  uma linha legada de quatro campos, que continua Unknown e não fecha a lacuna.
  O teste de capital da França também declara Paris como cidade antes de validar
  o fechamento. `make all && make test`: **2.602/2.602**, sem falhas ou warnings;
  `git diff --check` passou.
- A comparação das lacunas segue lexical e exata, sem lematização; variações
  morfológicas podem deixar uma lacuna aberta.

## Negação não é promovida como fato afirmativo

- A estrutura `Fact` não tem polaridade. Até existir essa representação, um
  detector lexical compartilhado rejeita frases com marcadores conhecidos de
  negação nos extratores `brain_extrair_fato`/`auto_extrair_fatos`, na API
  `semnet_learn_sentence` e na promoção episódica da consolidação. O treino usa
  os mesmos caminhos e também não cria nem reforça esses fatos; o reparo de
  checkpoints antigos não reextrai fatos afirmativos de episódios negativos.
- A frase continua sendo aprendida como texto: caracteres, léxico, preditor,
  associações e episódio bruto permanecem disponíveis. Isso não codifica a
  proposição negativa nem permite inferência estruturada a partir dela; a
  regressão de consulta garante que “O ferro NÃO é metal” não resulte em uma
  resposta semântica afirmativa quando não há outro fato positivo.
- A cobertura lexical inclui agora “tampouco”, “nenhuns”/“nenhumas” e
  construções negativas inequívocas como “de modo/forma/maneira/jeito algum” e
  “em/sob hipótese alguma”; maiúsculas portuguesas acentuadas também são
  normalizadas. Regressões confirmam que essas formas não geram fatos.
- A auditoria UTF-8 reproduziu falsos negativos em `não` decomposto (NFD), em
  `‘não’` entre aspas tipográficas e em `não` junto a travessões sem espaços.
  O comparador agora normaliza maiúsculas Latin-1 e marcas combinantes comuns;
  aspas, travessões, espaços e pontuação Unicode comuns delimitam tokens. Os
  testes também cobrem sequência UTF-8 truncada, token com mais de 63 bytes que
  começa por `nao` e marcador após entrada longa; um probe desses limites passou
  sob ASan/UBSan.
- Limite: isso não valida UTF-8 nem classifica toda a pontuação Unicode. A função
  percorre a string até NUL; sequências incompletas não foram reconhecidas nos
  casos testados, e pontuação fora do conjunto explícito ainda pode permanecer
  dentro de um token.
- **Auditoria delimitada de separadores Unicode:** antes da correção, um probe
  reproduziu falsos negativos para espaço de largura zero U+200B, NEL U+0085,
  espaço Ogham U+1680, aspas U+201A/U+201E, aspas angulares U+2039/U+203A e
  líderes de ponto U+2024/U+2025. A lista explícita também inclui as aspas
  tipográficas U+201B/U+201F. U+2060 WORD JOINER continuou sem ser tratado como
  separador: ele une os tokens e não é espaço nem pontuação. Dez regressões
  cobrem os nove casos de separação e esse controle. O probe recompilado sob
  ASan/UBSan retornou 1 para os nove casos e 0 para U+2060, sem relatos dos
  sanitizadores; isso não equivale a validar UTF-8 nem classificar todo Unicode.
- O detector continua deliberadamente sem escopo. Testes reproduzem falsos
  positivos em “O céu é azul, sem dúvida” (o marcador “sem” é literal), “O termo
  'não' é uma palavra” (menção) e “A casa não só é grande, como também é antiga”
  (uso aditivo). Em “O ferro é metal, mas o cobre não é metal”, a presença da
  negação bloqueia também a afirmação sobre ferro. Nenhuma exceção lexical local
  distingue esses usos com segurança sem análise de orações/menção; não foi
  aplicada uma correção de escopo abrangente.
- O leitor autônomo divide entrada nos terminadores `.`, `!`, `?`, `;` e quebra
  de linha: “O ferro é metal. O cobre não é metal.” e “A prata é metal; o papel
  não é metal.” preservam a afirmação positiva e ignoram a oração negativa.
  Cláusulas separadas apenas por vírgula ou conjunção continuam sob o filtro
  global da frase. A lista é lexical, portanto paráfrases futuras fora dos
  marcadores reconhecidos ainda exigem regressões antes de serem consideradas
  cobertas.
- Fatos afirmativos possivelmente gravados por versões anteriores a partir de
  negações não podem ser identificados com segurança: o checkpoint não liga o
  fato à sentença de origem nem guarda polaridade. Eles não são apagados nem
  migrados automaticamente.
- Regressões cobrem aprendizado central e consulta, extração autônoma, parser
  semântico direto, treino e consolidação, com controles positivos. Agora
  `test_brain` passou **338/338**, `test_autonomous` **251/251**,
  `test_training` **54/54**, `test_language` **177/177** e `test_memory`
  **120/120**; suíte completa **2.569/2.569**, sem warnings.

## Inferência após salvar e recarregar checkpoint

- `tests/test_brain.c` agora valida o ciclo completo: aprende “motor faz parte do carro” e “carro faz parte do veículo”, salva o checkpoint, cria outro cérebro, recarrega e infere “motor faz parte do veículo” com dois elos e confiança composta de 81%.
- O teste confirma que a conclusão inferida não foi gravada como fato direto e também verifica que o diálogo responde à pergunta após a recarga. A integração passou de 178 para **194 testes**; a suíte completa passa a **1.255 testes**.

## Validação estrita de UTF-8

- `language/utf8_util.h` agora aceita apenas sequências UTF-8 canônicas: rejeita bytes iniciais proibidos, continuações inválidas, codificações overlong, surrogates, valores acima de U+10FFFF e sequências truncadas. Em entradas malformadas, consome somente o byte inicial, preservando o comportamento de recuperação dos tokenizadores.
- `tests/test_language.c` cobre code points válidos de 1 a 4 bytes e esses casos inválidos. O módulo passou de 149 para **175 testes**.

## Truncamento UTF-8 e retomada de treino

- `morph_expandir_abreviacoes` agora só anexa code points completos: se o buffer acabar no meio de um acento, recua até a fronteira UTF-8 anterior em vez de produzir texto inválido.
- O estado de treino agora lê a linha `arquivo=` inteira para aceitar caminhos de corpus de até 1.023 bytes, sem o corte causado pelo prefixo da chave. Entradas maiores para corpus ou diretório de treino são rejeitadas explicitamente; um estado com caminho acima do limite também é recusado, sem retomada sobre um caminho truncado.
- `tests/test_autoregressivo.c` testa a saída com buffer insuficiente no meio de `é`. `tests/test_training.c` pausa e retoma um treino usando um caminho de corpus de 1.018 bytes e confirma que a retomada processa a frase seguinte.

## Validação numérica dos checkpoints

- A carga agora valida confiança de fatos e relações, além da importância dos episódios: o valor precisa ser numérico, finito e estar entre 0 e 1. `NaN`, infinito, texto inválido e valores fora do intervalo fazem `brain_load` falhar antes de substituir o cérebro ativo.
- `checkpoint_save` escreve a geração inteira em um diretório temporário e valida todos os destinos antes de publicar. Os arquivos anteriores são guardados para rollback durante a troca; em erro no meio, o salvamento restaura a geração anterior. O diretório mantém arquivos alheios ao checkpoint intactos.
- `tests/test_brain.c` cobre `nan`, `inf`, valores negativos, valores acima de 1 e texto não numérico; verifica que a carga falha sem alterar o cérebro ativo; e simula uma falha ao salvar sobre um checkpoint existente, depois recarrega e confirma que fatos e léxico antigos continuam coerentes. O teste de integração passou de 152 para **178 casos**.

## Inferência em cadeia para relações aprendidas

O cérebro agora encadeia também a relação **“faz parte de”**, além de
“é/são”, quando os fatos intermediários foram aprendidos. Por exemplo,
“motor faz parte do carro” e “carro faz parte do veículo” permitem
concluir “motor faz parte de veículo”; a confiança dos elos é composta
(81% neste exemplo de dois fatos).

- O aprendizado direto (`/aprender`, leitura de texto e treino) reconhece
  “faz parte de”, inclusive contrações como “do”, e grava essa relação
  na memória semântica.
- A inferência encadeada aceita apenas relações explicitamente permitidas
  (“é”, “são” e “faz parte de”), limita o caminho a oito elos e compõe a
  confiança dos fatos usados.
- A relação “de” continua disponível para consulta direta, mas não é
  presumida transitiva: aprender “livro de João” e “João de Rio” não
  autoriza concluir “livro de Rio”. Quando falta evidência, `/pensar`
  responde que ainda não há informação suficiente.
- Testes cobrem extração, aprendizado, inferência de dois elos e recusa
  de uma conclusão sem suporte.

## Consistência entre aprendizado direto e autônomo

- `brain_learn_text` agora registra também relações “são” e “de” na
  memória semântica e na rede semântica, junto com “é” e “faz parte de”.
  Assim, código que chama diretamente o núcleo aprende as mesmas
  relações que a leitura autônoma de arquivos.
- O aprendizado autônomo continua extraindo os fatos para resolver
  lacunas de conhecimento, mas não os grava de novo; isso evita reforço
  duplicado das relações ao passar pelo caminho central.
- `tests/test_brain.c` valida fatos “são/de”, relação na rede, inferência
  encadeada “baleias são animais” com dois elos e resposta do diálogo.
  Também confirma que “livro de João” + “João de Rio” não implica
  “livro de Rio”. A integração passou a **206 testes**; `make all &&
  make test` passou com **1.267/1.267 testes e zero warnings**.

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
- **Latência atual:** `test_respostas` mede cada chamada de
  `brain_respond` com `CLOCK_MONOTONIC` (tempo de parede, incluindo
  espera por locks e escalonamento), em 300 amostras e com 1.302
  episódios fixos. Em três execuções locais, a média ficou em
  **15,14–15,24 ms/resposta**, p95 em **18,09–18,22 ms** e máximo
  em **18,18–18,59 ms**; o teste exige média abaixo de 20 ms. Os números
  anteriores de 9,46 ms e ~11,37 ms vieram de `clock()` (tempo de
  CPU do processo), portanto não são medições de latência de parede.
  Sob ASan/UBSan, o teste pode exceder o limite por causa do custo do
  instrumentador; compare builds normais entre si.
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
  bigramas (`networks.bin` v1 não tem esse dado), então a carga limpa
  o preditor anterior e reconstrói bigramas/trigramas a partir dos
  episódios (`checkpoint_reconstruir_bigramas`, só episódios
  "Aprendeu: ..."). Logs de conversa ("Usuário: ...") não alimentam
  o preditor — senão a própria pergunta viraria vocabulário conhecido
  e o cérebro ecoaria perguntas. Como a carga substitui os episódios
  e zera os contadores antes de reconstruir, recargas repetidas não
  duplicam pesos e a retomada mantém a igualdade entre treino direto
  e treino em etapas (os fatos não geram sequências que nunca
  ocorreram, como "capital → de"). O formato do checkpoint **não
  mudou**.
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
- **Desempenho histórico do pré-filtro:** o filtro por prefixo de
  4 letras (strstr no texto dobrado) descartava a maioria dos
  episódios antes de comparar palavras. Na medição antiga, com
  ~1.008 episódios e 1.200 respostas, o caminho de busca caiu de
  ~0,70 para **~0,47–0,48 ms/resposta**. Esse número é do pré-filtro
  antigo, não da resposta completa com geração autorregressiva; a
  atribuição anterior de 0,48 ms ao `test_respostas` atual estava
  incorreta.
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
- `cognition/reasoning.c`: divide problemas e compara tokens completos
  e distintos; ignora palavras curtas/comuns, exige ao menos duas
  correspondências e cobertura mínima de 50%. Sem evidência suficiente,
  **diz que não sabe**; a confiança heurística fica entre 0,75 e 0,9.
- `cognition/planning.c`: planos com objetivo, etapas e passo atual.
- `language/autoregressive.c`: ver Etapa 2.
- Testes cobertos em `test_learning.c` e `test_brain.c`.

### Etapa 6 — Aprendizado contínuo
- `learning/experience.c`: experiências tipadas (fato, hipótese,
  previsão, feedback confirmado e interação neutra).
- `learning/plasticity.c`: recompensa positiva reforça conexões ativas;
  recompensa negativa as enfraquece; taxa zero não altera a rede.
- `learning/continuous_learning.c`: worker em segundo plano com fila e
  mutex compartilhado com o cérebro. Só fatos e feedback explícito com
  recompensa não nula treinam; perguntas do diálogo ficam neutras.
  Aplicação síncrona é mantida para testes.
- Testes cobertos em `tests/test_learning.c` — **168/168**.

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
- Testes: `tests/test_training.c` — **49/49** (épocas reforçam
  repetidos, consolidação promove fato repetido, progresso não piora,
  etapas = direto, limites, arquivo inexistente, antes/depois,
  salva/carrega e retomada com caminho longo).

## O que é simulação simplificada (honestidade técnica)

- Neurônios de estado contínuo (tanh); sem spiking neurons.
- Pensamento interno é avaliação/associação computacional, não
  consciência.
- Linguagem aprendida de exemplos pequenos e regras simples; sem
  fluência geral de um modelo de linguagem grande.
- Aprendizado em segundo plano existe como motor com thread, mas o
  chat usa o modo enfileirado (a thread não compete com o diálogo).

## Variante curta em perguntas estritas sobre capital

- `communication/dialogue.c` agora reconhece tanto “qual é a capital de/do/da/dos/das X?” quanto “qual a capital de/do/da/dos/das X?”. A consulta continua exigindo o país explícito e uma mesma frase factual que associe “capital de X” ao candidato; esse candidato precisa ter tipo City declarado explicitamente.
- Um candidato único responde com a frase original da evidência. Candidatos City distintos continuam produzindo conflito, inclusive após salvar/recarregar; sem evidência para o país perguntado não se reutiliza a capital de outro país.
- `learning/knowledge_gap.c` atribui expectativa City à variante curta sob o mesmo template estrito. Os testes positivos verificam fechamento apenas por candidato tipado; “antiga”, país sem fato de capital e candidato desconhecido não fecham a lacuna. Na etapa registrada aqui, “qual capital do Japão?” ainda não era um template; ele foi acrescentado posteriormente e hoje é uma forma estrita reconhecida.
- `test_brain` cobre resposta natural para Japão nas variantes então existentes, forma curta com “de” e após reload, conflito em ambas as ordens com reload, ausência de evidência e de correspondência entre países. O fluxo genérico continua para perguntas sem relação com os templates; quase correspondências com entidades conhecidas são recusadas pela auditoria de fronteiras registrada acima. `test_autonomous` cobre expectativa City e formas sintaticamente inválidas.
- Testes focados: integração **512/512**, autônomo **374/374**. `make all && make test`: **3.133/3.133**, sem falhas ou warnings; `git diff --check` aprovado.

## Auditoria do raciocínio simbólico `/pensar` para capitais

- A reprodução mostrou divergência em relação ao diálogo: `/pensar capital dos EUA?` não usava o alias válido; com dois candidatos, `/pensar capital do Japão?` concluía apenas o fragmento relacional `(capital, de, Japão)` sem resolver o candidato; e `/pensar capital de Paris?` aceitava o fragmento apesar de Paris estar explicitamente tipada como City. A forma completa podia cair no fallback textual e despejar a lista de fatos.
- O comando agora usa `dialogue_reasoning_respond`, que executa primeiro o mesmo resolvedor tipado do diálogo: Country explícito (ou alias direcional válido), evidência factual associada e candidato único explicitamente City. Conflito, falta de evidência e sujeito não-Country permanecem sem conclusão. O entailment simbólico e o fallback genérico seguem disponíveis para perguntas fora do template; o fluxo normal de diálogo não foi alterado.
- `test_brain` cobre capital tipada positiva, alias EUA, ausência de fato de capital, dois candidatos City, Paris como sujeito City e uma consulta genérica fora do template. O smoke test do binário confirmou Washington via EUA, recusa da ambiguidade e recusa de Paris.
- No CLI, salvei o estado e reiniciei com `--carregar`; as mesmas cinco respostas antes/depois foram idênticas: EUA → Washington; Paris recusada por não ser Country; Japão ambíguo sem escolha; fallback genérico textual; e entailment direto de `cachorro é animal`. Assim, alias, tipos e os dois candidatos City persistiram no checkpoint.
- Validação: integração **843/843**; suíte completa `make all && make test` **3.584/3.584**, sem falhas; `git diff --check` limpo.

## Auditoria sanitizada de integração, memória semântica e concorrência

- ASan/UBSan passaram na integração (**849/849**) e na memória semântica (**279/279**), sem diagnóstico dos sanitizadores.
- A primeira execução de TSAN reproduziu uma corrida real durante `auto_learn_file`: o worker lia `assoc_count` dentro da verificação de limites enquanto a thread principal alterava a mesma memória associativa por `assoc_add` em `auto_associar_frase`.
- A correção sincroniza `auto_associar_frase_contando` com `brain->lock` e protege as consultas públicas de limites com o mesmo lock. O guard executado pelo worker chama a variante `_locked`, pois já mantém esse mutex durante a verificação; isso evita lock recursivo.
- `test_brain` agora inclui uma regressão que processa 128 frases por aprendizado autônomo síncrono enquanto o worker permanece ativo. Após a correção, TSAN passou na integração (**849/849**) sem novas corridas.
- Validação final: `make all && make test` passou em todos os 12 alvos; memória **279/279**, integração **849/849**, aprendizado autônomo **453/453** e armazenamento neural **996/996**. `git diff --check` aprovado.

## Dataset conversacional de demonstração

- Foi adicionado `data/dataset_contexto_conversacional.tsv`, com 24 respostas de exemplo distribuídas em oito intenções. `dialogue_dataset` valida e carrega o conjunto separadamente da memória semântica; a troca de dataset preserva o conjunto ativo se o arquivo novo for inválido.
- O chat carrega o TSV padrão ao iniciar e oferece `/conversas <arquivo.tsv>` para carregar outro conjunto válido. O diálogo usa exemplos para saudações e intenções reconhecidas; eles não viram fatos nem alteram pesos neurais. Esta entrega não implementa aprendizado a partir de respostas/correções do usuário.
- `test_dialogue_dataset` cobre validação, intenções, seleção rotativa e falha transacional do carregamento. A validação da suíte isolada e do smoke test do CLI será registrada após execução.

## Validação isolada do dataset conversacional

- No worktree limpo baseado no `main` confirmado, `make all && make test` passou nos 13 binários, totalizando **3.621/3.621** verificações, incluindo **22/22** do novo teste focado; sem warnings de compilação.
- O smoke test do CLI confirmou a carga automática dos 24 exemplos, resposta de “bom dia” pelo conjunto e recarga com `/conversas data/dataset_contexto_conversacional.tsv`.
- `git diff --check` passou. A validação foi executada no worktree isolado, sem alterar o estado local preexistente em `/workspace/model.brain`.

## Expansão local do dataset conversacional para 96 exemplos

- A base publicada no commit `c3e766758bd3aa36d45bfde771b68e4f402637a3` permanece com 24 exemplos. Nesta worktree local, o TSV foi expandido para **96 exemplos em dez intenções**, com 72 novas variações de saudação, explicação, esclarecimento, correção, concisão e conversa leve.
- Foram acrescentadas intenções explícitas para respostas naturais a `nada` e `tipo oq?`, incluindo variantes como `não tenho nada em mente`, `tô sem assunto` e `tipo o que?`. A pontuação é normalizada nas falas curtas; saudações compostas como `oi tudo bem` continuam podendo recuperar respostas aprendidas, sem serem interceptadas como saudações vazias.
- A carga do TSV continua separada da memória semântica e não aprende fatos, episódios ou pesos a partir dos exemplos. Regressões verificam que a carga preserva as contagens de fatos e episódios, que as respostas a `nada` e `tipo oq?` são úteis e que a variação continua em rodízio.
- O CLI real carregou os 96 padrões; na sequência `oi`, `nada`, `oi`, `tipo oq?`, respondeu com acolhimento após `nada` e sugeriu temas após `tipo oq?`. A regressão existente de resposta aprendida a `oi tudo bem` também continua passando.
- `make all && make test`: **3.631/3.631**, incluindo `test_dialogue_dataset` **32/32**, sem falhas ou warnings; `git diff --check` limpo. Nenhum treinamento foi executado.
- Esta expansão permanece local e sem commit/push. O `corpus.zip` não foi integrado nem usado nesta implementação.
