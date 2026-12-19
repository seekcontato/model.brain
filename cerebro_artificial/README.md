# Cérebro Neural Artificial

Um cérebro artificial em **C11** (só biblioteca padrão + Pthreads) que cresce
progressivamente: neurônios individuais, redes especializadas, memória
distribuída, pensamento em dois planos, aprendizado contínuo, metabolismo
cognitivo, neurogênese e intencionalidade — conforme o planejamento de
referência v1.0 em [`../PLANO.md`](../PLANO.md).

> **O que funciona de verdade e o que é simulação simplificada**
>
> Funciona de verdade: neurônios e sinapses com ativação e plasticidade,
> Alfabeto Breg v1.0 (62 IDs), redes de caracteres/léxico/semântica,
> memória distribuída com recall por pista, consolidação e esquecimento
> com proteção, pensamento duplo, raciocínio com incerteza ("não sei" em
> vez de inventar), previsão autorregressiva de palavras, criação de
> palavras novas, aprendizado contínuo em segundo plano, aprendizado
> autônomo lendo textos em português (com curiosidade: perguntas sem
> resposta viram lacunas resolvidas por leituras posteriores),
> metabolismo com estados e orçamento, neurogênese e poda, intenções
> com limites, persistência com checkpoints e chat de terminal.
> O modo de **treino** (`/treinar`) usa os arquivos como treino de
> verdade: várias épocas sobre o mesmo texto, reforço do que se repete
> (plasticidade Hebbiana), previsão de próxima palavra treinada no
> corpus com medida de progresso por época, consolidação de padrões
> repetidos para a memória semântica e treino em etapas com pausa e
> retomada — sempre no mesmo cérebro que responde no chat.
> As **respostas** (1.2.0) são **autorregressivas de verdade**: o
> cérebro **gera** a resposta palavra por palavra com o preditor
> (bigrama no primeiro passo, trigrama depois — sem trigrama a
> frase para, em vez de emendar duas frases diferentes), a partir
> das palavras da pergunta; a melhor lembrança **guia** a geração
> (as palavras dela viram sementes extras e o candidato mais
> próximo dela vence), e só se a geração não conseguir compor nada
> a lembrança vira a resposta (limiar 2,0). Perguntas factuais sem evidência
> suficiente são recusadas e registradas como lacunas; falas não interrogativas
> ou palavras sem correspondência recebem um pedido de contexto, sem criar fatos
> nem lacunas. "funcionar", "funciona" e "funciono" casam pelo radical, e "vc"
> vira "você" na entrada. A geração compõe
> sequências aprendidas e pode errar o sentido — é um gerador, não
> um oráculo. Ele sabe quem é (Cérebro Neural, criado pelo Sergio)
> e responde saudações ("oi", "olá", "bom dia") com uma saudação
> de volta.
>
> Simulação simplificada: os "neurônios" são unidades de estado contínuo
> (não há disparos elétricos simulados — spiking neurons ficam para uma
> versão futura); o "pensamento interno" é um processo computacional de
> avaliação e associação, **não** uma afirmação de consciência; a
> linguagem é aprendida de exemplos pequenos e de regras simples do
> português — o cérebro não é um modelo de linguagem grande e não
> conversa com fluência geral. Ele responde bem sobre o que aprendeu e
> admite quando não sabe. O aprendizado autônomo só registra o que
> está escrito no texto (fatos "X é Y" / "X são Y" / "X de Y" /
> "X faz parte de Y" e a declaração explícita "X é sigla de Y"); ele
> não completa nem inventa fatos.

## Como compilar

Pré-requisitos: `gcc` e `make` (Linux; no Termux: `pkg install clang make`).

```bash
cd cerebro_artificial
make
```

Compila com `-std=c11 -Wall -Wextra -O2`, sem erros e sem warnings.
O binário fica em `build/cerebro`.

## Como rodar o chat de demonstração

```bash
./build/cerebro
```

O cérebro já nasce sabendo algumas coisas ("cachorro é animal",
"gato é animal", "o céu é azul", "eu gosto de aprender") e trata o
usuário por "Senhor", como um assistente formal.

Comandos dentro do chat:

| Comando | O que faz |
| --- | --- |
| `/sair` | Encerra (Ctrl+D também encerra) |
| `/status` | Mostra neurônios, sinapses, palavras, memórias, estado metabólico |
| `/memoria` | Mostra episódios recentes |
| `/aprender <texto>` | Ensina um fato ou texto novo ao cérebro |
| `/pensar <pergunta>` | Raciocina com profundidade e responde com a confiança |
| `/ler <arquivo.txt>` | Lê um arquivo .txt e aprende sozinho dele |
| `/conversas <arquivo.tsv>` | Carrega um dataset de respostas conversacionais |
| `/lacunas` | Mostra as perguntas sem resposta (lacunas abertas) |
| `/auto <pasta> [checkpoint]` | Aprende de todos os .txt da pasta e salva checkpoint |
| `/treinar <arquivo.txt> [epocas] [frases_por_etapa] [dir] [max_etapas]` | Treina em épocas e etapas, com relatório |
| `/retomar <dir_treino> [max_etapas]` | Continua um treino pausado de onde parou |
| `/salvar <dir>` | Salva um checkpoint no diretório |

Ao iniciar no diretório `cerebro_artificial`, o chat carrega
`data/dataset_contexto_conversacional.tsv`, com 96 exemplos em dez intenções
conversacionais. O diálogo reconhece intenções explícitas e alterna as respostas
associadas; isso dá variedade a saudações, pedidos de explicação e correções, e
inclui acompanhamentos comuns como `nada` e `tipo oq?`. O conjunto é separado da
memória semântica: carregar seus exemplos não cria fatos nem episódios, e não
altera os pesos do modelo. `/conversas` permite trocar o conjunto ativo por
outro TSV válido durante a sessão. A seleção é por intenção, não por aprendizado
personalizado; o Brain ainda não aprende com respostas ou correções do usuário.
`bem sei lá` é tratado como uma resposta leve de intenção `idle_nothing`. Quando
uma palavra isolada ou uma formulação maior não tem correspondência, o diálogo
pede contexto em vez de encerrar com "Não sei responder". Isso não vale para
perguntas factuais sem evidência, que continuam recusadas sem gerar uma resposta
inventada. `o que comer?` mantém a rota de sugestão: com contexto aprendido como
`Quero comer arroz e feijão.`, o cérebro pode recuperar "Comer arroz e feijão.";
sem contexto pertinente, pede esclarecimento.

Exemplo:

```
Você: o que é o cachorro?
Cérebro: Sobre "o que é o cachorro?": cachorro é animal. ...
Você: qual é a capital da França?
Cérebro: Não sei responder isso ainda, Senhor.
Você: /aprender a capital da França é Paris
Você: qual é a capital da França?
Cérebro: Sobre "qual é a capital da França?": a capital da França é Paris. ...
```

O cérebro também encadeia fatos aprendidos quando a relação tem uma regra
transitiva explícita. Para categorias, ensine `lobo é canídeo` e `canídeo é
mamífero`; depois pergunte `lobo é mamífero?`. Para relações estruturais,
ensine `motor faz parte do carro` e `carro faz parte do veículo`; depois
pergunte `o motor faz parte do veículo?`. O diálogo e `/pensar` concluem com
base nos fatos, exibindo confiança e número de elos. As cadeias aceitas são
`é`/`são` e `faz parte de`, limitadas a 8 elos; a confiança é composta pelos
elos usados. Sem evidência suficiente, o cérebro preserva a incerteza.

O comando `/aprender`, `/ler` e o treino também registram relações `de` e
`faz parte de`. Relações `de` podem ser consultadas quando coincidem
exatamente com o fato ensinado, mas não são encadeadas nem invertidas: saber
`livro de João` não permite concluir `livro de Maria` nem `João de livro`.
Relações arbitrárias, como `ama`, também não são presumidas transitivas.

A declaração estrita `EUA é sigla de Estados Unidos.` grava a relação
direcional `(eua, sigla de, estados unidos)`. Ela não usa `é` como identidade,
não é transitiva e não promove `EUA` a Country. A forma reconhecida exige um
alias de um token e um destino de um ou dois tokens; caixa alta ou aparência de
sigla, por si só, não cria o vínculo. Na pergunta estrita de capital, o diálogo
resolve no máximo um destino, somente quando único e explicitamente Country, e
usa a evidência de capital e City desse destino. Destinos múltiplos, cadeia ou
ciclo de aliases, destino Unknown/não-Country e capitais divergentes entre
alias e nome canônico são recusados.

O vínculo é armazenado como uma relação comum com tipo `Unknown`; não altera o
formato do checkpoint. Registros legados de quatro campos continuam `Unknown`,
e nenhum alias é criado na ausência da relação explícita.

As formas reconhecidas são `qual é a capital de/do/da/dos/das X?`, `qual a
capital de/do/da/dos/das X?`, `qual capital de/do/da X?` e `capital
de/do/da/dos/das X?`, com X de uma ou duas palavras. Todas exigem Country
explícito, uma cidade explicitamente tipada, evidência factual de capital e
exatamente um `?` ASCII final. Pontuação ASCII adicional no corpo da pergunta
não é aceita como separador de tokens. Maiúsculas/minúsculas são aceitas; a
comparação de entidades também admite a equivalência NFC/NFD Latin-1 limitada já
implementada, mas não remove diacríticos (`França` e sua forma decomposta
coincidem; `Franca` não).

Uma consulta quase igual ao template, com modificadores, prefixos/sufixos,
pontuação inválida ou grafia alterada, não pode recuperar fatos parciais pelo
gerador genérico. Quando a forma aponta para um país/alias reconhecido, ela é
recusada de modo explícito; consultas sem relação com o template seguem o fluxo
normal. A variante não suportada `qual capital dos/das X?` também é recusada,
sem ampliar os templates que respondem. Assim, `EUAx`, `capital dos EUA-extra?`,
`capital dos Estados Unidos extra?`, `capital do Japão extra?` e pontuação
repetida não produzem respostas de capital por coincidência lexical.

O comando `/pensar` usa o mesmo resolvedor estrito para essas perguntas de
capital: exige país explícito (ou alias válido), evidência factual e um único
candidato explicitamente tipado como City. Assim, alias, ambiguidade e um
sujeito tipado como cidade — por exemplo, `Paris` — recebem as mesmas decisões
conservadoras do diálogo; um fragmento relacional como `capital de Paris` não
basta para concluir a resposta. Perguntas fora dos templates de capital
continuam usando o entailment simbólico e o fallback genérico existentes.

### Carregar um checkpoint salvo

```bash
./build/cerebro --carregar /tmp/ck1
```

O checkpoint restaura léxico, rede linguística, fatos, episódios,
conceitos e relações, além do nome e do tick. O diretório do
checkpoint é criado com todos os pais que faltarem (estilo
`mkdir -p`): salvar em `a/b/c` funciona mesmo sem `a` existir.

## Aprendizado autônomo: o cérebro lê sozinho

Em vez de ensinar fato por fato com `/aprender`, o cérebro pode ler
textos em português e aprender sozinho deles:

```bash
# Aprende de um arquivo e entra no chat (dá para testar com pipe):
./build/cerebro --ler data/fatos_exemplo.txt
echo "qual é a capital da frança?" | ./build/cerebro --ler data/fatos_exemplo.txt

# Aprende de todos os .txt de uma pasta e salva um checkpoint no final:
./build/cerebro --auto pasta_de_textos
./build/cerebro --auto pasta_de_textos /tmp/meu_checkpoint
```

Dentro do chat, `/ler <arquivo.txt>` faz o mesmo que `--ler`, e
`/auto <pasta> [checkpoint]` faz o mesmo que `--auto`.

O que a leitura aprende de cada frase (frase por frase, separada por
ponto final, `!`, `?` ou quebra de linha):

- **palavras novas** no léxico (via Alfabeto Breg);
- **fatos** `"X é Y"`, `"X são Y"`, `"X de Y"`, `"X faz parte de Y"` e a
  declaração estrita `"X é sigla de Y"`
  na memória semântica
  (ex.: de *"A capital da França é Paris"* saem `capital é paris` e
  `capital de frança`);
- **episódios** com os trechos lidos;
- **associações** entre os conceitos que aparecem juntos na frase.

Linhas vazias e lixo (só pontuação, só números, palavra solta) são
ignoradas. A leitura é feita em lotes de **50 frases**: a cada lote o
cérebro faz um `brain_tick` (consolidação/esquecimento), para não
travar o chat em arquivos grandes.

### Curiosidade: lacunas de conhecimento

Quando o cérebro não sabe responder uma pergunta, ele anota a
pergunta como **lacuna de conhecimento** (com uma intenção de
aprendizado, origem `curiosidade`, no IntentionManager) e avisa no
chat. Veja com `/lacunas`. Quando um texto lido depois trouxer um
fato cujo sujeito ou objeto bata com a pergunta, a lacuna é marcada
como resolvida (e a intenção, concluída) — e o cérebro passa a
responder. Lacunas são estado da sessão: não vão para o checkpoint.

Exemplo:

```
Você: qual é a capital da frança?
Cérebro: Não sei responder isso ainda, Senhor.
[curiosidade] Anotei essa dúvida como lacuna de conhecimento. ...
Você: /ler data/fatos_exemplo.txt
[leitura] data/fatos_exemplo.txt: 5 frases aprendidas, 18 palavras novas,
7 fatos novos, 5 episódios, 8 associações, 5 lacunas resolvidas.
Você: qual é a capital da frança?
Cérebro: Sobre "qual é a capital da frança?": capital é paris. ...
```

### Limites de segurança da leitura

A leitura respeita os limites existentes (neurônios, sinapses, RAM
estimada e a permissão de aprendizado): se um limite for atingido, ela
para e avisa o motivo, sem aprender o resto do texto.

## Treino: o cérebro usa os arquivos como treino

`/ler` guarda as frases como episódios e fatos. `/treinar` vai além:
usa o arquivo como **treino de verdade** — várias passagens sobre o
mesmo texto, reforçando o que se repete e consolidando conhecimento.

> **Um só cérebro, sem modelo separado.** O treino atualiza as
> mesmas redes que respondem no chat — lexical, semântica,
> autorregressiva e associações — e o que o cérebro aprende
> conversando alimenta o mesmo cérebro. Não há cópia separada nem
> modelo externo (não é GGUF, Qwen ou LFM: é o cérebro neural do
> próprio projeto).

```bash
# Treina 3 épocas (padrão) e sai, com relatório no final:
./build/cerebro --treinar data/corpus_treino_exemplo.txt
./build/cerebro --treinar data/corpus_treino_exemplo.txt 5

# No chat:
Você: /treinar data/corpus_treino_exemplo.txt 3
```

O que o treino faz, por época:

1. **Várias passagens sobre o mesmo texto.** A época 1 aprende tudo
   (palavras, fatos, previsão de próxima palavra, associações). As
   épocas seguintes só reforçam: o que aparece mais vezes fica mais
   forte (plasticidade Hebbiana); o que aparece uma vez só fica fraco
   (confiança ~0.6).
2. **Previsão autorregressiva treinada no texto.** O módulo
   autorregressivo aprende a prever a próxima palavra no corpus, e o
   treino mostra a medida por época — o acerto da previsão (top-1)
   numa amostra do próprio texto. Dá para ver o treino melhorando:
   no corpus de exemplo, de **1% antes do treino para 70% na época 1**
   e **71% na época 3**.
   Cada frase é treinada como uma sequência independente; ponto,
   `!`, `?`, `;` e quebra de linha impedem que bigramas/trigramas liguem
   artificialmente o fim de uma frase ao começo da próxima.
3. **Consolidação de conhecimento.** No fim de cada época, a
   consolidação promove padrões repetidos da memória episódica para
   a memória semântica (fatos e conceitos). O que foi consolidado
   aparece nas respostas e sobrevive a `/salvar` + `--carregar`.

Exemplo real (corpus `data/corpus_treino_exemplo.txt`, 18 frases,
"a capital da França é Paris" 5 vezes):

```
Antes do treino:
Você: qual é a capital da frança?
Cérebro: Não sei responder isso ainda, Senhor.

./build/cerebro --treinar data/corpus_treino_exemplo.txt 3
[treino] Epoca 1 concluida: previsao 70%, confianca media dos fatos 0.73
[treino] Epoca 2 concluida: previsao 71%, confianca media dos fatos 0.79
[treino] Epoca 3 concluida: previsao 71%, confianca media dos fatos 0.85
[treino] Relatorio — data/corpus_treino_exemplo.txt
  frases processadas: 54 (18 por epoca)
  palavras novas: 25
  fatos novos: 12 (fracos: 0, fortes: 15)
  fatos consolidados: 22
  associacoes: 12 novas, 57 reforcadas
  previsao da proxima palavra: base 1% -> epoca 1: 70% -> epoca 2: 71% -> epoca 3: 71%
  confianca media dos fatos: base 0.90 -> epoca 1: 0.73 -> epoca 2: 0.79 -> epoca 3: 0.85

Depois do treino (carregando o checkpoint do treino):
Você: qual é a capital da frança?
Cérebro: Sobre "qual é a capital da frança?": capital é paris. ...
```

O acerto salta da base para a época 1 e depois se mantém (a previsão
não muda quando só se reforçam contagens), enquanto a confiança média
dos fatos cresce época após época — as duas medidas estão no relatório.

No corpus padrão, o treino preserva após checkpoint os tipos explícitos
Country/City e a relação `EUA é sigla de Estados Unidos`. Depois do reload,
“capital dos EUA?” responde Washington como em `/ler`; entidades sem tipo
continuam `Unknown`, e duas capitais City em conflito não são escolhidas.

Uma regressão adicional compara duas épocas de treino direto com treino
interrompido em etapas e retomado usando um cérebro novo a cada `--retomar`.
Com Country/City, o alias explícito EUA, a capital Washington e duas capitais
conflitantes para o Japão, ambos os checkpoints recarregados respondem
“A capital dos Estados Unidos é Washington.”; Córdoba continua `Unknown` e a
consulta do Japão permanece ambígua. O smoke test com `--treinar`, `--retomar`
e `--carregar` confirmou respostas idênticas.

### Treino em etapas (para arquivos grandes no telefone)

Por limitação de memória/tokens no telefone, o treino pode ser feito
em **etapas**: o arquivo é processado em lotes de N frases, com
checkpoint salvo entre as etapas, e dá para parar e continuar depois
sem recomeçar do zero.

```bash
# 3 frases por etapa, no máximo 1 etapa por vez:
./build/cerebro --treinar data/corpus_treino_exemplo.txt 3 3 treino_exemplo 1
[treino] etapa 1: epoca 1/3, 3/18 frases desta epoca, 3 frases no total.
  estado: pausado apos 1 etapas. Use /retomar para continuar.

# Continua de onde parou (1 etapa por vez):
./build/cerebro --retomar treino_exemplo 1
[treino] Retomando "data/corpus_treino_exemplo.txt": epoca 1/3, frase 3/18.
[treino] etapa 2: epoca 1/3, 6/18 frases desta epoca, 6 frases no total.

# Ou continua até o fim de uma vez:
./build/cerebro --retomar treino_exemplo
```

No chat é igual: `/treinar <arquivo> [epocas] [frases_por_etapa]
[dir] [max_etapas]` e `/retomar <dir_treino> [max_etapas]`. O
diretório de treino (padrão: `treino_<nome-do-arquivo>`) guarda o
checkpoint do cérebro e o estado do treino (época, frase, fatos
repetidos, pares palavra→próxima e associações) — parar no meio e
retomar dá o mesmo resultado que treinar direto. Caminhos do corpus e do
diretório de treino têm limite de 1023 bytes; valores maiores são
rejeitados em vez de truncados. Se o treino já estiver concluído, o
cérebro avisa e não re-treina: para treinar de novo, apague o diretório.

O treino respeita os limites do plano (neurônios, sinapses, RAM e
orçamento de energia) e treina em lotes de 50 frases (tick +
plasticidade a cada lote): se um limite for atingido, ele pausa com
o estado salvo e avisa o motivo — depois é só retomar.

## Aprendizado contínuo condicionado ao conteúdo

O texto de cada `Experience` agora determina a representação neural que
recebe o feedback. O vínculo é explícito e persistível:

- Cada token lexical tem um neurônio lexical único, registrado em
  `token_bindings.txt`; o texto ativa esses neurônios e as conexões
  direcionadas entre tokens adjacentes. Tokens compartilhados reutilizam o
  vínculo; tokens diferentes recebem neurônios distintos — **sem projeção
  por hash**.
- Recompensa positiva ou negativa modifica somente as conexões associadas à
  sequência daquela experiência. Conexões genéricas ou não relacionadas
  ficam intactas; hipóteses, previsões, interações neutras e recompensa zero
  não aplicam plasticidade.
- Tokens/IDs duplicados, neurônios lexicais sem vínculo, endpoints de
  sinapses inexistentes, ligações lexicais ambíguas e UTF-8 inválido são
  recusados. O texto da experiência é limitado a 255 bytes, a 128 tokens e
  a 127 bytes por token; entradas fora desses limites não são truncadas.
- O crescimento verifica antes os limites globais de 10.000 neurônios,
  100.000 sinapses e estimativa de 512 MiB, além da permissão/callback de
  crescimento. Se a validação ou alocação falhar, a experiência não deixa
  uma associação parcial.
- O checkpoint novo acrescenta `adaptive_network.bin` e
  `token_bindings.txt`. Checkpoints antigos que não têm nenhum dos dois
  carregam uma rede adaptativa limpa (32 neurônios genéricos e 31 sinapses);
  um par incompleto ou inválido falha sem trocar o cérebro ativo. O formato
  novo de `networks.bin` e `adaptive_network.bin` é o v2 portátil, com
  inteiros little-endian, campos serializados individualmente e floats
  IEEE-754 binary32.
- `brain_save` drena o worker sob uma barreira que também bloqueia o
  aprendizado direto e submissões concorrentes até o snapshot terminar; isso
  impede que uma experiência entre na fila depois da drenagem e fique fora
  do checkpoint.

## Como rodar os testes

```bash
make test
```

Roda 13 binários de teste (3.646 testes no total):

| Teste | Cobre |
| --- | --- |
| `test_input` (9) | Leitura de linhas longas, linhas consecutivas e última linha sem quebra final |
| `test_neurons` (152) | Neurônios, sinapses, redes, regiões, agendador |
| `test_language` (279) | Alfabeto Breg, caracteres, léxico, morfologia, semântica, sintaxe, criação lexical, autorregressão e validação estrita de UTF-8 |
| `test_memory` (279) | Memória distribuída, episódica, semântica, inferência em cadeia, relações diretas e bloqueio de inferências não sustentadas, associativa, consolidação, esquecimento |
| `test_learning` (202) | Plasticidade seletiva por conteúdo, vínculos lexicais, colisão de IDs, entradas inválidas, concorrência da fila, neurogênese, poda, metabolismo, intenções e raciocínio |
| `test_brain` (849) | Integração, checkpoint adaptativo, round-trip de vínculos, retomada de aprendizado, alias direcional explícito, recusas de declarações negativas/interrogativas, resolução estrita de capital incluindo a forma elíptica, limites de carga e salvamento transacional |
| `test_autonomous` (453) | Aprendizado autônomo: texto/arquivo/pasta, comparação da pasta `--auto` com `--ler`, tipos Country/City e alias EUA após checkpoint, desconhecidos fail-closed, inferência sustentada, lixo ignorado, lacunas e limites |
| `test_training` (97) | Treino: reforço, etapas/retomada, equivalência de treino direto/retomado com corpus tipado e alias EUA, corpus padrão versus `/ler`, `Unknown` e capitais ambíguas fail-closed após checkpoint |
| `test_neural_storage` (996) | Cabeçalho v2 little-endian, round-trip, limites, truncamento em cada prefixo de fixtures v1/v2, contagens maliciosas, bytes extras e fixture v1 |
| `test_respostas` (110) | Respostas melhores: inferência de categoria, consulta direta de “de”, desconhecimento factual seguro, fallback para formulações desconhecidas, identidade, saudações, checkpoint legado e benchmark de latência (`CLOCK_MONOTONIC`, 300 chamadas, 1.304 episódios fixos) |
| `test_geracao` (78) | Resposta generativa: geração com palavras aprendidas, recusa de pergunta factual sem evidência antes/depois de checkpoint, término (máx. 20 palavras, sem loop/repetição), corte do fim, múltiplas sementes e geração após carregar checkpoint v2 |
| `test_autoregressivo` (108) | Resposta autorregressiva (1.2.0): fato com objeto completo, reparo de fato malformado no load v1, pergunta sem evidência recusada, trigrama com backoff e sem emenda de frases, raiz da palavra, abreviações e truncamento em fronteira UTF-8 |
| `test_dialogue_dataset` (34) | Carga de 96 padrões, dez intenções, variação de saudações, acompanhamentos “nada”/“tipo oq?”/“bem sei lá”, preservação de fatos e do dataset ativo após erro |

> **Compatibilidade de checkpoints:** novas gravações de `networks.bin` usam
> a versão portátil 2; o carregador mantém leitura de checkpoints v1. Como o
> v1 grava cabeçalho e arrays brutos de `Neuron`/`Synapse` sem metadados de ABI,
> sua interpretação só é segura em uma plataforma compatível com aquela que o
> gravou; o arquivo não permite detectar com certeza uma incompatibilidade.
> Os arquivos novos
> `adaptive_network.bin` e `token_bindings.txt` são opcionais somente em
> conjunto: se ambos faltarem, a carga cria a rede adaptativa legada limpa;
> se apenas um existir ou o par for inválido, a carga falha sem substituir o
> estado ativo. O restante do aprendizado salvo continua disponível.
>
> A leitura exige o comprimento exato do payload antes de alocar as redes:
> v2 usa registros fixos de 44 bytes por neurônio e 40 por sinapse; v1 usa os
> tamanhos nativos de `Neuron` e `Synapse`. Antes de criar a rede, v2 percorre
> todos os registros com os mesmos decodificadores usados na carga final e
> rejeita campos que não cabem nos tipos locais ou um ID que impediria gerar o
> próximo ID. Depois reposiciona o arquivo e decodifica novamente, evitando
> manter um segundo parser sujeito a divergência. Cabeçalhos ou payloads
> truncados, contagens acima dos limites e bytes extras também são rejeitados.
> `brain_load` calcula o orçamento global restante descontando a rede
> linguística e a adaptativa que serão substituídas, e aplica esse saldo antes
> de carregar cada rede. Uma falha mantém intactos o léxico, a memória e as
> redes em uso.
>
> A suíte testa cada prefixo estritamente menor que arquivos neurais v1 e v2,
> incluindo cortes dentro de campos e registros. A leitura focada de
> `test_neural_storage` e `test_brain` também é executada sob ASan e UBSan.

## Estrutura do projeto

```
cerebro_artificial/
├── main.c
├── Makefile
├── core/          (brain, neuron, synapse, neural_network, neural_region, scheduler)
├── cognition/     (verbal_thought, internal_thought, reasoning, planning, intention, association, self_correction)
├── language/      (breg_alphabet, character_network, lexical_network, morphology, semantic_network, syntax_network, word_generator, autoregressive)
├── memory/        (distributed_memory, episodic_memory, semantic_memory, associative_memory, consolidation, forgetting)
├── learning/      (continuous_learning, plasticity, neurogenesis, neural_death, experience, knowledge_gap, autonomous_learning, training)
├── metabolism/    (cognitive_metabolism, energy_budget, activity_control)
├── communication/ (dialogue, dialogue_dataset, input, output)
├── storage/       (neural_storage, vocabulary_storage, checkpoint)
├── security/      (permissions, limits)
├── tests/         (test_neurons, test_memory, test_language, test_learning, test_brain, test_autonomous, test_training, test_dialogue_dataset)
└── data/          (brain, vocabulary, memory, checkpoints, fatos_exemplo.txt, corpus_treino_exemplo.txt, dataset_contexto_conversacional.tsv)
```

## Alfabeto Breg v1.0

Base oficial de codificação, 62 IDs: espaço, quebra de linha, pontuação
(`. , ; : ! ? ' " ( ) -`), números `0-9`, letras `a-z` e os acentos
`á à â ã é ê í ó ô õ ú ü ç`. O vocabulário cresce sem limite sobre esses
62 IDs de caracteres.

## Limites de segurança

Limites padrão: 10.000 neurônios, 100.000 sinapses, 512 MB de RAM,
100 ciclos de pensamento, 10 intenções ativas. Intenções autônomas têm
prioridade, orçamento e limite de execução; o crescimento neural pode
ser desativado por permissão.
