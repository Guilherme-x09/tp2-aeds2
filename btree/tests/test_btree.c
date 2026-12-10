/* Testes automáticos da Árvore B: compara com um modelo simples (vetor de presença)
 e confere TODAS as propriedades da árvore após cada operação. */
#include "../include/btree.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>

#define ARQ "tmp_teste.idx"
#define N 600

static bool presente[N + 1];

static void conferir(ArvoreB *a, int esperado_total)
{
    int total, alt;
    assert(btree_verificar(a, &total, &alt));
    assert(total == esperado_total);
}

static void conferir_tudo(ArvoreB *a)
{
    int cont = 0;
    for (int k = 1; k <= N; k++)
    {
        int64_t off = -1;
        bool achou = btree_buscar(a, k, &off);
        assert(achou == presente[k]);
        if (achou)
        {
            assert(off == (int64_t)k * 100);
            cont++;
        }
    }
    conferir(a, cont);
}

int main(void)
{
    ArvoreB a;
    int total = 0;
    remove(ARQ);
    assert(btree_criar(ARQ, &a));
    conferir(&a, 0);

    /* T1: inserção crescente (splits em cascata, aumento de altura) */
    for (int k = 1; k <= 200; k++)
    {
        assert(btree_inserir(&a, k, (int64_t)k * 100));
        presente[k] = true;
        total++;
        conferir(&a, total);
    }
    assert(!btree_inserir(&a, 50, 1)); /* duplicada rejeitada */
    conferir_tudo(&a);
    printf("T1 insercao crescente ........ OK\n");

    /* T2: remoção em ordem crescente (underflow, concatenação, redução de altura) */
    for (int k = 1; k <= 200; k++)
    {
        assert(btree_remover(&a, k));
        presente[k] = false;
        total--;
        conferir(&a, total);
    }
    assert(a.cabecalho.raiz == PAGINA_NULA);
    assert(!btree_remover(&a, 1));
    printf("T2 remocao crescente ......... OK\n");

    /* T3: inserção decrescente, remoção decrescente */
    for (int k = 300; k >= 1; k--)
    {
        assert(btree_inserir(&a, k, (int64_t)k * 100));
        presente[k] = true;
        total++;
    }
    conferir_tudo(&a);
    for (int k = 300; k >= 1; k--)
    {
        assert(btree_remover(&a, k));
        presente[k] = false;
        total--;
        conferir(&a, total);
    }
    printf("T3 ordem decrescente ......... OK\n");

    /* T4: operações aleatórias contra o modelo */
    srand(12345);
    for (int it = 0; it < 20000; it++)
    {
        int k = rand() % N + 1;
        if (rand() % 100 < 55)
        {
            bool ok = btree_inserir(&a, k, (int64_t)k * 100);
            assert(ok == !presente[k]);
            if (ok)
            {
                presente[k] = true;
                total++;
            }
        }
        else
        {
            bool ok = btree_remover(&a, k);
            assert(ok == presente[k]);
            if (ok)
            {
                presente[k] = false;
                total--;
            }
        }
        conferir(&a, total);
        if (it % 1000 == 0)
            conferir_tudo(&a);
    }
    conferir_tudo(&a);
    printf("T4 20000 ops aleatorias ...... OK (total final = %d)\n", total);

    /* T5: persistência — fecha, reabre e confere tudo */
    btree_fechar(&a);
    ArvoreB b;
    assert(btree_abrir(ARQ, &b));
    conferir_tudo(&b);
    assert(btree_inserir(&b, 1, 100) == !presente[1]);
    btree_fechar(&b);
    remove(ARQ);
    printf("T5 persistencia (reabrir) .... OK\n");

    printf("\nTodos os testes passaram.\n");
    return 0;
}
