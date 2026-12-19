# Makefile - Cérebro Neural Artificial.
# Compila o chat de terminal e os testes de todos os módulos.
# Uso: make | make test | make clean
# Em pt-BR.

CC = gcc
CFLAGS = -std=c11 -Wall -Wextra -O2 -I.
DEPFLAGS = -MMD -MP
LDLIBS = -lm -lpthread

# Todos os .c dos módulos (exceto main.c e tests/).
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
		communication/dialogue_dataset.c \
		communication/input.c \
	communication/output.c \
	storage/neural_storage.c \
	storage/vocabulary_storage.c \
	storage/checkpoint.c \
	security/permissions.c \
	security/limits.c

MODULE_OBJS = $(patsubst %.c,build/obj/%.o,$(MODULE_SRCS))
TEST_BRAIN_MODULE_OBJS = $(filter-out build/obj/storage/neural_storage.o,$(MODULE_OBJS)) \
	build/test_obj/storage/neural_storage.o
TARGET = build/cerebro

TESTES = \
	build/test_input \
	build/test_neurons \
	build/test_language \
	build/test_memory \
	build/test_learning \
	build/test_brain \
	build/test_autonomous \
	build/test_training \
	build/test_neural_storage \
	build/test_respostas \
	build/test_geracao \
		build/test_autoregressivo \
		build/test_dialogue_dataset

# Saídas conhecidas de test_training.c. Não use curinga: make clean não
# deve remover dados do usuário que apenas compartilhem o mesmo prefixo.
TEST_OUTPUTS = \
	treino_teste_corpus.txt \
	treino_teste_1epoca \
	treino_teste_3epocas \
	treino_teste_antes_depois \
	treino_teste_direto \
	treino_teste_etapas \
	treino_teste_limites \
	treino_teste_progresso \
	treino_teste_salva \
	treino_teste_arq_longo \
	treino_teste_estado_longo

.PHONY: all test clean

all: $(TARGET)

$(TARGET): main.c $(MODULE_OBJS)
	@mkdir -p build
	$(CC) $(CFLAGS) -o $@ main.c $(MODULE_OBJS) $(LDLIBS)

# Os módulos são compilados uma vez e reutilizados por todos os executáveis.
build/obj/%.o: %.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) $(DEPFLAGS) -c -o $@ $<

build/test_%: tests/test_%.c $(MODULE_OBJS)
	@mkdir -p build
	$(CC) $(CFLAGS) -o $@ $< $(MODULE_OBJS) $(LDLIBS)

# Simula ABI com unsigned long de 32 bits apenas no teste de integração.
build/test_brain: tests/test_brain.c $(TEST_BRAIN_MODULE_OBJS)
	@mkdir -p build
	$(CC) $(CFLAGS) -o $@ $< $(TEST_BRAIN_MODULE_OBJS) $(LDLIBS)

build/test_obj/storage/neural_storage.o: storage/neural_storage.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) $(DEPFLAGS) -DNEURAL_STORAGE_TEST_ULONG_MAX=UINT32_MAX -c -o $@ $<

test: $(TESTES)
	./build/test_input
	./build/test_neurons
	./build/test_language
	./build/test_memory
	./build/test_learning
	./build/test_brain
	./build/test_autonomous
	./build/test_training
	./build/test_neural_storage
	./build/test_respostas
		./build/test_geracao
		./build/test_autoregressivo
		./build/test_dialogue_dataset

clean:
	rm -rf build $(TEST_OUTPUTS)

-include $(MODULE_OBJS:.o=.d)
