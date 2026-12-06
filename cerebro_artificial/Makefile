# Makefile - Cerebro Neural Artificial (Etapa 10).
# Compila o chat de terminal e os testes de todos os modulos.
# Uso: make | make test | make clean
# Em pt-BR.

CC = gcc
CFLAGS = -std=c11 -Wall -Wextra -O2 -I.
LDLIBS = -lm -lpthread

# Todos os .c dos modulos (exceto main.c e tests/).
MODULE_SRCS = \
	core/brain.c \
	core/neuron.c \
	core/synapse.c \
	core/neural_network.c \
	core/neural_region.c \
	core/scheduler.c \
	language/breg_alphabet.c \
	language/character_network.c \
	language/lexical_network.c \
	language/morphology.c \
	language/semantic_network.c \
	language/syntax_network.c \
	language/word_generator.c \
	language/autoregressive.c \
	language/geracao.c \
	memory/distributed_memory.c \
	memory/episodic_memory.c \
	memory/semantic_memory.c \
	memory/associative_memory.c \
	memory/consolidation.c \
	memory/forgetting.c \
	cognition/verbal_thought.c \
	cognition/internal_thought.c \
	cognition/reasoning.c \
	cognition/planning.c \
	cognition/intention.c \
	cognition/association.c \
	cognition/self_correction.c \
	learning/continuous_learning.c \
	learning/experience.c \
	learning/plasticity.c \
	learning/neurogenesis.c \
	learning/neural_death.c \
	learning/knowledge_gap.c \
	learning/autonomous_learning.c \
	learning/training.c \
	metabolism/cognitive_metabolism.c \
	metabolism/energy_budget.c \
	metabolism/activity_control.c \
	communication/dialogue.c \
	communication/input.c \
	communication/output.c \
	storage/neural_storage.c \
	storage/vocabulary_storage.c \
	storage/checkpoint.c \
	security/permissions.c \
	security/limits.c

TARGET = build/cerebro

TESTES = \
	build/test_neurons \
	build/test_language \
	build/test_memory \
	build/test_learning \
	build/test_brain \
	build/test_autonomous \
	build/test_training \
	build/test_respostas \
	build/test_geracao \
	build/test_autoregressivo

.PHONY: all test clean

all: $(TARGET)

$(TARGET): main.c $(MODULE_SRCS)
	@mkdir -p build
	$(CC) $(CFLAGS) -o $@ main.c $(MODULE_SRCS) $(LDLIBS)

# Cada teste linka com os .c dos modulos que usa (aqui: todos os modulos).
build/test_%: tests/test_%.c $(MODULE_SRCS)
	@mkdir -p build
	$(CC) $(CFLAGS) -o $@ tests/test_$*.c $(MODULE_SRCS) $(LDLIBS)

test: $(TESTES)
	./build/test_neurons
	./build/test_language
	./build/test_memory
	./build/test_learning
	./build/test_brain
	./build/test_autonomous
	./build/test_training
	./build/test_respostas
	./build/test_geracao
	./build/test_autoregressivo

clean:
	rm -rf build treino_teste_* treino_teste_corpus.txt
