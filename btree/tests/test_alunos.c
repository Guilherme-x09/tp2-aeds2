
#include "../include/btree.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>

#define ARQUIVO "data/teste_alunos.idx"
#define MAX_ID 300

static int existe[MAX_ID + 1]; /* modelo simples: existe[k] = 1 se k deve estar na árvore */
static int contador;           /* quantas chaves foram contadas na árvore */

/* percorre a árvore conferindo as propriedades; devolve a altura da subárvore */
static int verificar_pagina(ArvoreB *a, int numero, bool eh_raiz, long min, long max)
{
    PaginaB p;
    int altura_filhos = -1;

    assert(btree_ler_pagina(a, numero, &p));

    if (!eh_raiz)
    {
        assert(p.quantidade >= ORDEM);
    }
    else
    {
        assert(p.quantidade >= 1);
    }
    assert(p.quantidade <= MAX_CHAVES);

    for (int i = 0; i < p.quantidade; i++)
    {
        assert(p.chaves[i] > min && p.chaves[i] < max);
        if (i > 0)
        {
            assert(p.chaves[i - 1] < p.chaves[i]);
        }
        assert(p.offsets_dados[i] == (int64_t)p.chaves[i] * 10);
        assert(existe[p.chaves[i]]);
        contador++;
    }

    if (p.folha)
    {
        return 1;
    }

    for (int i = 0; i <= p.quantidade; i++)
    {
        long inf = (i == 0) ? min : p.chaves[i - 1];
        long sup = (i == p.quantidade) ? max : p.chaves[i];
        int h = verificar_pagina(a, p.filhos[i], false, inf, sup);

        if (altura_filhos < 0)
        {
            altura_filhos = h;
        }
        assert(h == altura_filhos); /* todas as folhas na mesma altura */
    }

    return altura_filhos + 1;
}

static int verificar(ArvoreB *a, int total)
{
    int altura = 0;
    contador = 0;

    if (a->cabecalho.raiz != PAGINA_NULA)
    {
        altura = verificar_pagina(a, a->cabecalho.raiz, true, -1, 1000000);
    }
    assert(contador == total);

    for (int k = 1; k <= MAX_ID; k++)
    {
        int64_t offset;
        bool achou = btree_buscar(a, k, &offset);
        assert(achou == (existe[k] != 0));
        if (achou)
        {
            assert(offset == (int64_t)k * 10);
        }
    }
    return altura;
}

static void teste_sequencial(void)
{
    ArvoreB a;
    int total = 0;

    for (int k = 0; k <= MAX_ID; k++) existe[k] = 0;

    assert(btree_criar(ARQUIVO, &a));

    /* 10, 20, ..., 170: força split, propagação e nova raiz (altura 3) */
    for (int k = 10; k <= 170; k += 10)
    {
        existe[k] = 1;
        total++;
        assert(btree_inserir(&a, k, (int64_t)k * 10));
        verificar(&a, total);
    }
    assert(verificar(&a, total) == 3);

    /* remover 10: concatenação, underflow no pai, propagação e altura 3 -> 2 */
    existe[10] = 0;
    total--;
    assert(btree_remover(&a, 10));
    assert(verificar(&a, total) == 2);

    /* chave inexistente: nada muda */
    assert(!btree_remover(&a, 10));
    assert(!btree_remover(&a, 999));
    verificar(&a, total);

    /* esvazia tudo, em ordem crescente */
    for (int k = 20; k <= 170; k += 10)
    {
        existe[k] = 0;
        total--;
        assert(btree_remover(&a, k));
        verificar(&a, total);
    }
    assert(a.cabecalho.raiz == PAGINA_NULA);

    btree_fechar(&a);
    printf("OK  sequencial (split, propagacao, concatenacao, reducao de altura)\n");
}

static void teste_aleatorio(void)
{
    for (int rodada = 0; rodada < 200; rodada++)
    {
        ArvoreB a;
        int total = 0;
        int n;

        srand((unsigned)rodada);
        for (int k = 0; k <= MAX_ID; k++) existe[k] = 0;
        assert(btree_criar(ARQUIVO, &a));

        n = 1 + rand() % MAX_ID;
        for (int i = 0; i < n; i++)
        {
            int k = 1 + rand() % MAX_ID;
            if (!existe[k])
            {
                existe[k] = 1;
                total++;
            }
            assert(btree_inserir(&a, k, (int64_t)k * 10));
        }
        verificar(&a, total);

        /* remoções em ordem aleatória (inclui chaves que não existem) */
        for (int i = 0; i < 3 * MAX_ID && total > 0; i++)
        {
            int k = 1 + rand() % MAX_ID;
            bool removeu = btree_remover(&a, k);

            assert(removeu == (existe[k] != 0));
            if (removeu)
            {
                existe[k] = 0;
                total--;
            }
            if (i % 5 == 0 || total < 8)
            {
                verificar(&a, total);
            }
        }

        /* remove o que sobrou */
        for (int k = 1; k <= MAX_ID; k++)
        {
            if (existe[k])
            {
                assert(btree_remover(&a, k));
                existe[k] = 0;
                total--;
            }
        }
        verificar(&a, 0);
        assert(a.cabecalho.raiz == PAGINA_NULA);
        btree_fechar(&a);
    }
    printf("OK  aleatorio (200 rodadas de insercoes e remocoes)\n");
}

static void teste_persistencia(void)
{
    ArvoreB a;
    int total = 0;

    for (int k = 0; k <= MAX_ID; k++) existe[k] = 0;
    assert(btree_criar(ARQUIVO, &a));

    for (int k = 1; k <= 100; k++)
    {
        existe[k] = 1;
        total++;
        assert(btree_inserir(&a, k, (int64_t)k * 10));
    }
    for (int k = 1; k <= 100; k += 3)
    {
        existe[k] = 0;
        total--;
        assert(btree_remover(&a, k));
    }
    btree_fechar(&a); /* "encerra o programa" */

    assert(btree_abrir(ARQUIVO, &a)); /* "executa novamente" */
    verificar(&a, total);

    existe[200] = 1;
    total++;
    assert(btree_inserir(&a, 200, 2000)); /* continua funcionando depois de reabrir */
    verificar(&a, total);
    btree_fechar(&a);

    printf("OK  persistencia (fechar, reabrir, continuar usando)\n");
}

int main(void)
{
    teste_sequencial();
    teste_aleatorio();
    teste_persistencia();
    remove(ARQUIVO);
    printf("Todos os testes passaram.\n");
    return 0;
}
