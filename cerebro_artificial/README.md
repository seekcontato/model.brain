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

## Como rodar os testes

```bash
make test
```

Roda 6 binários de teste (675 testes no total):

| Teste | Cobre |
| --- | --- |
| `test_neurons` (152) | Neurônios, sinapses, redes, regiões, agendador |
| `test_language` (129) | Alfabeto Breg, caracteres, léxico, morfologia, semântica, sintaxe, criação lexical, autorregressão |
| `test_memory` (67) | Memória distribuída, episódica, semântica, associativa, consolidação, esquecimento |
| `test_learning` (136) | Plasticidade, neurogênese, poda, aprendizado contínuo, metabolismo, intenções, raciocínio, pensamento duplo, autocorreção |
| `test_brain` (82) | Integração: aprender, responder, não saber, tick, checkpoint, diálogo |
| `test_autonomous` (109) | Aprendizado autônomo: ler texto/arquivo/pasta, fatos "é/são/de", lixo ignorado, lacuna registrada e resolvida, limites |

## Estrutura do projeto

```
cerebro_artificial/
├── main.c
├── Makefile
├── core/          (brain, neuron, synapse, neural_network, neural_region, scheduler)
├── cognition/     (verbal_thought, internal_thought, reasoning, planning, intention, association, self_correction)
├── language/      (breg_alphabet, character_network, lexical_network, morphology, semantic_network, syntax_network, word_generator, autoregressive)
├── memory/        (distributed_memory, episodic_memory, semantic_memory, associative_memory, consolidation, forgetting)
├── learning/      (continuous_learning, plasticity, neurogenesis, neural_death, experience, knowledge_gap, autonomous_learning)
├── metabolism/    (cognitive_metabolism, energy_budget, activity_control)
├── communication/ (dialogue, input, output)
├── storage/       (neural_storage, vocabulary_storage, checkpoint)
├── security/      (permissions, limits)
├── tests/         (test_neurons, test_memory, test_language, test_learning, test_brain, test_autonomous)
└── data/          (brain, vocabulary, memory, checkpoints, fatos_exemplo.txt)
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
