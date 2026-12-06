# Projeto: Cérebro Neural Artificial — Planejamento Arquitetural de Referência v1.0

## Visão geral

Cérebro artificial composto por várias redes neurais especializadas, com neurônios individuais, memória distribuída, pensamento em dois planos, aprendizado contínuo, metabolismo cognitivo e capacidade de desenvolver seu próprio vocabulário.

Objetivo: arquitetura que cresce progressivamente, em vez de começar como um modelo gigante e fechado.

Características fundamentais:

- Redes neurais especializadas por função.
- Neurônios individuais com identidade e características próprias.
- Sinapses dinâmicas.
- Nascimento e morte de neurônios.
- Memória distribuída nas redes neurais.
- Aprendizado contínuo.
- Pensamento verbal e pensamento interno.
- Raciocínio e previsão autorregressiva.
- Criação de novas palavras.
- Intenções e objetivos próprios, dentro de limites definidos.
- Metabolismo cognitivo.
- Conversação simultânea ao aprendizado.

Princípio: não haverá uma única rede responsável por toda a inteligência. As capacidades surgirão da colaboração entre redes especializadas.

## Arquitetura geral

- **Núcleo de coordenação neural**
- **Redes cognitivas** — pensamento, raciocínio, planejamento e decisão
- **Redes linguísticas** — caracteres, palavras, conceitos e linguagem
- **Redes de memória** — experiências, associações e lembranças
- **Redes adaptativas** — aprendizado, plasticidade e neurogênese
- **Metabolismo cognitivo** — controla recursos, atividade e prioridades
- **Sistema de intenções** — gera, avalia e acompanha objetivos
- **Interface de comunicação** — entrada, saída e interação com o usuário

As redes não são independentes de maneira absoluta: têm conexões de comunicação e podem compartilhar informações, mantendo suas especializações.

## Núcleo neural

### Neurônios

Cada neurônio tem: ID, estado, potencial, energia (orçamento metabólico simulado), especialização, idade, importância, conexões, plasticidade. Podem mudar de especialização conforme as experiências.

### Sinapses

Origem, destino, peso sináptico, força, histórico de ativação, taxa de modificação, estado ativo/inativo. Fortalecidas ou enfraquecidas conforme o aprendizado.

### Atividade neural

Recebimento de sinais, integração, alteração de estado, ativação de conectados, propagação, formação de padrões. Começar com neurônios de estado contínuo ou discreto; depois, spiking neurons.

## Redes neurais especializadas

| Rede | Responsabilidade |
| --- | --- |
| Percepção | Interpretar informações recebidas |
| Caracteres | Processar o Alfabeto Breg |
| Lexical | Reconhecer e armazenar palavras |
| Morfológica | Aprender sílabas, prefixos e sufixos |
| Semântica | Aprender conceitos e significados |
| Sintática | Aprender estruturas de frases |
| Associativa | Relacionar conhecimentos |
| Memória | Recuperar experiências |
| Raciocínio | Avaliar problemas e hipóteses |
| Planejamento | Organizar objetivos e etapas |
| Intencionalidade | Produzir e selecionar intenções |
| Linguagem | Construir respostas |
| Autocorreção | Detectar e corrigir erros |
| Aprendizado | Modificar os conhecimentos |
| Predição | Prever sequências e acontecimentos |
| Criatividade | Combinar conhecimentos para produzir ideias |

## Sistema de pensamento em dois planos

**Primeiro plano (verbal):** interpretar perguntas, organizar ideias, consultar memórias, formular frases, prever palavras seguintes, corrigir a formulação, produzir respostas.

**Segundo plano (interno):** associações, recuperação de lembranças, hipóteses, avaliação de possibilidades, detecção de contradições, identificação de conhecimentos ausentes, sugestão de correções, trabalho em objetivos secundários.

Fluxo: ENTRADA → interpretação e ativação das memórias → primeiro plano / segundo plano → troca de informações e revisão → RESPOSTA.

O segundo plano é um processo computacional de avaliação e associação, não uma afirmação de consciência ou experiência subjetiva.

## Memória distribuída

A memória faz parte das próprias redes neurais — não há apenas um banco de dados central. Uma lembrança é representada por padrões distribuídos de atividade e conexões (ex.: "Um cachorro correu no parque" ativa representações de cachorro, correr, parque e as relações entre eles).

Tipos: imediata, curto prazo, episódica, semântica, procedural, associativa, contextual.

Esquecimento: enfraquecer conexões pouco utilizadas, eliminar redundâncias, preservar padrões importantes, consolidar, transferir representações. Com proteção para informações importantes.

## Sistema lexical — Alfabeto Breg v1.0

Base oficial de codificação: 62 IDs — espaço, quebra de linha, pontuação, números, a–z, á à â ã é ê í ó ô õ ú ü ç. Os 62 IDs originais são mantidos sem alteração.

- **Rede de caracteres:** sequências de caracteres e padrões (ex.: `c a c h o r r o`, cada caractere vira seu ID).
- **Rede lexical:** identidade das palavras, com identificador lexical próprio.
- **Rede morfológica:** sílabas, prefixos, sufixos, radicais, padrões de formação.
- **Rede semântica:** significados e relações (ex.: `cachorro → animal → mamífero`).
- **Criação de palavras:** identificar conceito, verificar se existe palavra adequada, criar nova estrutura lexical, avaliar, propor significado, relacionar com conhecidos, armazenar, reavaliar com o uso. O alfabeto não tem limite de vocabulário: os 62 IDs codificam caracteres, o vocabulário pode crescer.

## Sistema autorregressivo

Previsão sequencial: estimar o próximo elemento dados os anteriores (ex.: "Eu gosto de" → aprender, estudar, conversar, animais). Codificação de entrada, representação contextual, previsão, avaliação, geração sequencial, monitoramento de coerência. Integrado às redes linguísticas e semânticas. Prever a próxima palavra não é o mesmo que raciocinar: geração e raciocínio são componentes diferentes que colaboram.

## Sistema de raciocínio

Identificar o problema, recuperar conhecimentos, dividir problemas complexos, criar hipóteses, comparar alternativas, identificar contradições, avaliar evidências, selecionar conclusão, verificar resultado. Com mecanismo de incerteza: se não há informação suficiente, reconhecer que não sabe em vez de inventar.

## Sistema de intencionalidade

Intenções inspiradas nas humanas: curiosidade, exploração, aprendizado, comunicação, criatividade, planejamento, autocorreção, memorização, resolução.

Intenções artificiais: melhorar previsão, otimizar recursos, desenvolver representações novas, identificar padrões, avaliar o próprio desempenho, investigar limitações, melhorar estratégias de aprendizado.

Cada intenção tem: identificador, objetivo, prioridade, contexto de origem, estado, recursos necessários, condição de conclusão, limite de execução. Com controlador de prioridades, limites de recursos e regras de segurança.

## Metabolismo cognitivo

Orçamento computacional simulado (não energia biológica real).

Estados: repouso, percepção, conversação, pensamento, pensamento profundo, aprendizado, consolidação, recuperação.

Controla: neurônios ativos, frequência de processamento, profundidade de raciocínio, prioridade de cada rede, crescimento neural, consumo de RAM, distribuição entre conversação e treinamento.

Pensamento adaptativo: pergunta simples → processamento direto; pergunta complexa → mais redes e mais ciclos internos. Com limites contra processamento infinito.

## Neurogênese e morte neural

**Nascimento:** quando uma rede precisa de mais capacidade, não representa padrões adequadamente, especialização insuficiente, demanda de aprendizado justifica expansão.

**Desenvolvimento:** nasce com parâmetros iniciais, recebe estímulos, forma conexões, participa de padrões, desenvolve especialização.

**Morte:** redundantes, pouco utilizados, baixa contribuição, sem comprometer conhecimentos importantes. Avaliar conexões e preservar padrões úteis antes. Remoção gradual e reversível nos primeiros estágios.

## Aprendizado contínuo

Receber informação → interpretar → ativar redes → produzir previsões → comparar com resultados/feedback → atualizar conexões → consolidar → avaliar crescimento neural.

Distinguir fatos fornecidos, hipóteses, previsões e feedback confirmado — nem toda conversa fornece um alvo correto de treinamento.

Inferência e treinamento coordenados: conversar com o conhecimento disponível enquanto o treinamento atualiza o modelo em segundo plano, com cópias consistentes dos parâmetros / sincronização.

## Autocorreção e monitoramento

Detecta: frases incompletas, contradições, palavras inadequadas, previsões de baixa confiança, respostas sem evidências, falhas de recuperação de memória. Sem ciclos intermináveis de revisão.

## Arquitetura de software em C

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

## Estruturas fundamentais em C

```c
typedef struct {
    unsigned long id;
    float activation;
    float potential;
    float energy;
    float importance;
    unsigned int age;
    unsigned int region_id;
    int alive;
} Neuron;
```

```c
typedef struct {
    unsigned long source_id;
    unsigned long target_id;
    float weight;
    float strength;
    float learning_rate;
    int active;
} Synapse;
```

```c
typedef struct {
    unsigned int id;
    Neuron *neurons;
    Synapse *synapses;
    unsigned int neuron_count;
    unsigned int synapse_count;
    unsigned int capacity;
} NeuralNetwork;
```

```c
typedef struct {
    float complexity;
    float uncertainty;
    unsigned int reasoning_depth;
    int internal_thought_active;
    int verbal_thought_active;
} CognitiveState;
```

```c
typedef struct {
    unsigned long id;
    unsigned int priority;
    unsigned int state;
    float resource_budget;
    char description[128];
} Intention;
```

Primeira especificação, não o código final. Ainda precisa de controle de memória, sincronização, validação e formatos persistentes.

## Concorrência

Processos: verbal (conversação), interno (pensamento não verbal), aprendizado (treinamento), memória (consolidação), metabólico (recursos), estrutural (crescimento e poda). Pthreads, filas de mensagens, mutexes, snapshots de parâmetros. Redes processadas em lotes, sem uma thread por neurônio.

## Persistência

Arquivos separados para neurônios, sinapses, parâmetros, vocabulário, associações, experiências, intenções, versões de treinamento. Binário versionado para estruturas e pesos; JSON para configurações e inspeção. Checkpoints e backups.

## Segurança e estabilidade

Limite de neurônios, sinapses, RAM, ciclos de pensamento; controle de crescimento; validação de alterações; proteção contra corrupção; registro de mudanças estruturais; recuperação de checkpoints; limites para intenções autônomas. Redes não modificam estruturas críticas enquanto outros processos as utilizam.

## Plano de desenvolvimento (etapas verificáveis)

1. **Núcleo neural** — neurônios, sinapses, redes especializadas, ativação, comunicação entre redes. Resultado: cérebro neural mínimo funcionando.
2. **Alfabeto e linguagem** — 62 IDs Breg, codificação, rede de caracteres, armazenamento lexical. Resultado: reconhecer e processar palavras.
3. **Memória distribuída** — representações distribuídas, associações, recuperação, consolidação. Resultado: aprender e recuperar experiências.
4. **Pensamento duplo** — primeiro e segundo planos, comunicação entre eles, autocorreção. Resultado: processamento verbal e interno.
5. **Raciocínio e autorregressão** — previsão sequencial, hipóteses, avaliação, planejamento. Resultado: produzir respostas e resolver problemas simples.
6. **Aprendizado contínuo** — plasticidade, experiências, treinamento paralelo, consolidação. Resultado: aprender sem interromper a conversa.
7. **Metabolismo cognitivo** — orçamento de recursos, profundidade adaptativa, gerenciamento de atividade. Resultado: controlar o esforço computacional.
8. **Neurogênese e morte neural** — nascimento, especialização, poda, preservação de conhecimento. Resultado: modificar a própria estrutura neural.
9. **Intencionalidade** — objetivos, curiosidade funcional, exploração, prioridades. Resultado: iniciar tarefas internas limitadas sem depender de uma pergunta a cada momento.
10. **Integração** — redes trabalhando juntas, persistência, desempenho, estabilidade. Resultado: primeira versão integrada.

## Critérios de funcionalidade

Neural (criar e ativar neurônios), sináptica (modificar conexões pelo aprendizado), lexical (aprender palavras), semântica (relações entre conceitos), memória (recuperar experiências), autocorreção, pensamento duplo, autorregressão, criação lexical, metabolismo, neurogênese, poda, aprendizado contínuo, intencionalidade. Cada etapa com testes automatizados antes de avançar.

## Decisões técnicas iniciais

| Item | Decisão |
| --- | --- |
| Linguagem | C11 |
| Concorrência | Pthreads |
| Dependências | Biblioteca padrão inicialmente |
| Redes | Implementação própria |
| Neurônios | Alocação dinâmica |
| Sinapses | Estruturas dinâmicas |
| Persistência | Binário versionado + JSON |
| Comunicação | Filas de mensagens |
| Treinamento | Incremental |
| Interface | Terminal inicialmente |

## Identidade do projeto

Um cérebro que se desenvolve: redes com especializações, neurônios que se desenvolvem, conexões que mudam com a experiência, memória distribuída, palavras aprendidas e inventadas, pensamento em dois planos, raciocínio com processamento adicional, aprendizado contínuo, estrutura que cresce e se reorganiza, intenções que originam novas tarefas.

Recomendação final: primeira versão = cérebro neural pequeno, funcional e persistente — núcleo, redes especializadas e comunicação entre elas primeiro; depois linguagem, memória, pensamento e aprendizado; por último neurogênese, metabolismo avançado e intencionalidade.
