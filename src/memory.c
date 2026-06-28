#include <stdio.h>
#include <stdlib.h>

#include "memory.h"
#include "config.h"
#include "page_table.h"
#include "tlb.h"

static signed char physical_memory[NUM_FRAMES][FRAME_SIZE];

/*
 * Indica qual página está carregada em cada quadro.
 * Valor -1 indica quadro livre.
 */
static int frame_to_page[NUM_FRAMES];

static FILE *backing = NULL;

void memory_init(FILE *backing_store)
{
    backing = backing_store;

    for (int i = 0; i < NUM_FRAMES; i++) {
        frame_to_page[i] = -1;

        for (int j = 0; j < FRAME_SIZE; j++) {
            physical_memory[i][j] = 0;
        }
    }
}

static int find_free_frame(void)
{
    for (int i = 0; i < NUM_FRAMES; i++) {
        if (frame_to_page[i] == -1) {
            return i;
        }
    }

    return -1;
}

int handle_page_fault(int page)
{
    /*
     * 1. Procura quadro livre.
     * 2. Se nao houver, seleciona pagina vitima (menor aging_counter).
     * 3. Invalida a vitima na tabela de paginas e no TLB.
     * 4. Le a pagina correta do BACKING_STORE.bin.
     * 5. Atualiza frame_to_page e a tabela de paginas.
     * 6. Retorna o numero do quadro.
     */

    int frame = find_free_frame();

    if (frame == -1) {
        int victim_page = select_victim_page();

        /* Quadro ocupado pela vitima sera reutilizado. */
        frame = page_table_get_frame(victim_page);

        /* Invalida a vitima na tabela de paginas e no TLB. */
        page_table_invalidate(victim_page);
        tlb_remove(victim_page);

        /* Marca o quadro como livre antes de recarrega-lo. */
        frame_to_page[frame] = -1;
    }

    if (backing == NULL) {
        fprintf(stderr, "Erro interno: BACKING_STORE nao inicializado.\n");
        exit(1);
    }

    /* Le os PAGE_SIZE bytes da pagina (acesso aleatorio ao arquivo). */
    if (fseek(backing, (long) page * PAGE_SIZE, SEEK_SET) != 0) {
        fprintf(stderr, "Erro: fseek no BACKING_STORE.\n");
        exit(1);
    }

    size_t lidos = fread(physical_memory[frame], sizeof(signed char),
                         PAGE_SIZE, backing);
    if (lidos != PAGE_SIZE) {
        fprintf(stderr, "Erro: leitura incompleta do BACKING_STORE.\n");
        exit(1);
    }

    /* Atualiza os mapeamentos quadro->pagina e pagina->quadro. */
    frame_to_page[frame] = page;
    page_table_update(page, frame);

    return frame;
}

int select_victim_page(void)
{
    int victim = -1;
    unsigned char min_counter = 0;

    for (int page = 0; page < PAGE_TABLE_SIZE; page++) {
        if (!page_table_is_valid(page)) {
            continue;
        }

        unsigned char counter = page_table_get_aging_counter(page);

        /* Primeira pagina valida encontrada ou contador menor. */
        if (victim == -1 || counter < min_counter) {
            min_counter = counter;
            victim = page;
        }
    }

    return victim;
}

signed char read_memory(int frame, int offset)
{
    return physical_memory[frame][offset];
}

int get_page_loaded_in_frame(int frame)
{
    if (frame < 0 || frame >= NUM_FRAMES) {
        return -1;
    }

    return frame_to_page[frame];
}
