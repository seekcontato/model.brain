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
> palavras novas, aprendizado contínuo em segundo plano, metabolismo com
> estados e orçamento, neurogênese e poda, intenções com limites,
> persistência com checkpoints e chat de terminal.
>
> Simulação simplificada: os "neurônios" são unidades de estado contínuo
> (não há disparos elétricos simulados — spiking neurons ficam para uma
> versão futura); o "pensamento interno" é um processo computacional de
> avaliação e associação, **não** uma afirmação de consciência; a
> linguagem é aprendida de exemplos pequenos e de regras simples do
> português — o cérebro não é um modelo de linguagem grande e não
> conversa com fluência geral. Ele responde bem sobre o que aprendeu e
> admite quando não sabe.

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
conceitos e relações, além do nome e do tick.

## Como rodar os testes

```bash
make test
```

Roda 5 binários de teste (566 testes no total):

| Teste | Cobre |
| --- | --- |
| `test_neurons` (152) | Neurônios, sinapses, redes, regiões, agendador |
| `test_language` (129) | Alfabeto Breg, caracteres, léxico, morfologia, semântica, sintaxe, criação lexical, autorregressão |
| `test_memory` (67) | Memória distribuída, episódica, semântica, associativa, consolidação, esquecimento |
| `test_learning` (136) | Plasticidade, neurogênese, poda, aprendizado contínuo, metabolismo, intenções, raciocínio, pensamento duplo, autocorreção |
| `test_brain` (82) | Integração: aprender, responder, não saber, tick, checkpoint, diálogo |

## Estrutura do projeto

```
cerebro_artificial/
├── main.c
├── Makefile
├── core/          (brain, neuron, synapse, neural_network, neural_region, scheduler)
├── cognition/     (verbal_thought, internal_thought, reasoning, planning, intention, association, self_correction)
├── language/      (breg_alphabet, character_network, lexical_network, morphology, semantic_network, syntax_network, word_generator, autoregressive)
├── memory/        (distributed_memory, episodic_memory, semantic_memory, associative_memory, consolidation, forgetting)
├── learning/      (continuous_learning, plasticity, neurogenesis, neural_death, experience)
├── metabolism/    (cognitive_metabolism, energy_budget, activity_control)
├── communication/ (dialogue, input, output)
├── storage/       (neural_storage, vocabulary_storage, checkpoint)
├── security/      (permissions, limits)
├── tests/         (test_neurons, test_memory, test_language, test_learning, test_brain)
└── data/          (brain, vocabulary, memory, checkpoints)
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
