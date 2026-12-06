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
> a lembrança vira a resposta (limiar 2,0). Abaixo disso, "não
> sei" + lacuna. "funcionar", "funciona" e "funciono" casam pelo
> radical, e "vc" vira "você" na entrada. A geração compõe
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
> está escrito no texto (fatos "X é Y" / "X são Y" / "X de Y"); ele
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
| `/lacunas` | Mostra as perguntas sem resposta (lacunas abertas) |
| `/auto <pasta> [checkpoint]` | Aprende de todos os .txt da pasta e salva checkpoint |
| `/treinar <arquivo.txt> [epocas] [frases_por_etapa] [dir] [max_etapas]` | Treina em épocas e etapas, com relatório |
| `/retomar <dir_treino> [max_etapas]` | Continua um treino pausado de onde parou |
| `/salvar <dir>` | Salva um checkpoint no diretório |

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
- **fatos** `"X é Y"`, `"X são Y"` e `"X de Y"` na memória semântica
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
retomar dá o mesmo resultado que treinar direto. Se o treino já
estiver concluído, o cérebro avisa e não re-treina: para treinar de
novo, apague o diretório.

O treino respeita os limites do plano (neurônios, sinapses, RAM e
orçamento de energia) e treina em lotes de 50 frases (tick +
plasticidade a cada lote): se um limite for atingido, ele pausa com
o estado salvo e avisa o motivo — depois é só retomar.

## Como rodar os testes

```bash
make test
```

Roda 10 binários de teste (957 testes no total):

| Teste | Cobre |
| --- | --- |
| `test_neurons` (152) | Neurônios, sinapses, redes, regiões, agendador |
| `test_language` (129) | Alfabeto Breg, caracteres, léxico, morfologia, semântica, sintaxe, criação lexical, autorregressão |
| `test_memory` (67) | Memória distribuída, episódica, semântica, associativa, consolidação, esquecimento |
| `test_learning` (136) | Plasticidade, neurogênese, poda, aprendizado contínuo, metabolismo, intenções, raciocínio, pensamento duplo, autocorreção |
| `test_brain` (83) | Integração: aprender, responder, não saber, tick, checkpoint, diálogo |
| `test_autonomous` (110) | Aprendizado autônomo: ler texto/arquivo/pasta, fatos "é/são/de", lixo ignorado, lacuna registrada e resolvida, limites |
| `test_training` (45) | Treino: épocas reforçam repetidos, consolidação, progresso não piora, etapas (parar e retomar = direto), limites, antes/depois |
| `test_respostas` (69) | Respostas melhores: melhor lembrança vence, limiar de relevância ("não sei"), identidade, saudações, checkpoint antigo, desempenho |
| `test_geracao` (71) | Resposta generativa: gerar com palavras aprendidas, trava de assunto desconhecido, término (máx. 20 palavras, sem loop/repetição), corte do fim (nunca termina em palavra de função), múltiplas sementes (vence o candidato mais próximo do guia; sem guia, a frase válida mais longa), "como vc pode", geração após carregar checkpoint v1 |
| `test_autoregressivo` (95) | Resposta autorregressiva (1.2.0): fato com objeto completo, reparo de fato malformado no load, trigrama com backoff e sem emenda de frases, raiz da palavra e abreviações, autorregressivo primeiro com a memória como guia |

> **Compatibilidade de checkpoints:** o formato do checkpoint não
> mudou (mesma versão do `networks.bin`, mesmos arquivos). Um
> checkpoint salvo por uma versão anterior continua carregando
> (`--carregar <dir>` ou `/salvar` + abrir de novo) — o treino
> que você já fez não se perde quando o programa é atualizado.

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
├── communication/ (dialogue, input, output)
├── storage/       (neural_storage, vocabulary_storage, checkpoint)
├── security/      (permissions, limits)
├── tests/         (test_neurons, test_memory, test_language, test_learning, test_brain, test_autonomous, test_training)
└── data/          (brain, vocabulary, memory, checkpoints, fatos_exemplo.txt, corpus_treino_exemplo.txt)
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
