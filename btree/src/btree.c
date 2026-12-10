#include "../include/btree.h"

#include <assert.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>

static long offset_pagina(int numero)
{
    long offset;
    offset = sizeof(CabecalhoIndice) + numero * sizeof (PaginaB);

    return offset;
}

static void pagina_inicializar(PaginaB *pagina, bool folha)
{
    pagina->quantidade = 0;
    pagina->folha = folha;
    for (int i = 0; i < MAX_CHAVES; i++)
    {
        pagina->chaves[i] = 0;  /* valor padrao? */
        pagina->offsets_dados[i] = -1;

    }
    for (int i = 0; i < MAX_FILHOS; i++)
    {
        pagina->filhos[i] = PAGINA_NULA;
    }
    
}

static bool salvar_cabecalho(ArvoreB *arvore)
{

    if (fseek(arvore->arquivo, 0, SEEK_SET) != 0) {
        return false;
    }

    if (fwrite(
        &arvore->cabecalho,
        sizeof(CabecalhoIndice),
        1,
        arvore->arquivo
    ) != 1) {
        return false;
    }

    fflush(arvore->arquivo);
    return true;
}


bool btree_criar(const char *nome_arquivo, ArvoreB *arvore)
{
    arvore->arquivo = fopen(nome_arquivo, "w+b");

    if (arvore->arquivo == NULL) {
        return false;
    }

    arvore->cabecalho.raiz = PAGINA_NULA;
    arvore->cabecalho.proxima_pagina = 0;

    return salvar_cabecalho(arvore);
}

bool btree_abrir(const char *nome_arquivo, ArvoreB *arvore)
{

    arvore->arquivo = fopen(nome_arquivo, "r+b");

    if (arvore->arquivo == NULL) {
        return btree_criar(nome_arquivo, arvore);
    }

    rewind(arvore->arquivo);

    if (fread(
        &arvore->cabecalho,
        sizeof(CabecalhoIndice),
        1,
        arvore->arquivo
    ) != 1) {
        fclose(arvore->arquivo);
        arvore->arquivo = NULL;
        return false;
    }

    return true;
}

void btree_fechar(ArvoreB *arvore)
{

    if (arvore != NULL && arvore->arquivo != NULL) {
        salvar_cabecalho(arvore);
        fclose(arvore->arquivo);
        arvore->arquivo = NULL;
    }
}

/* leitura e escrita das paginas*/

bool btree_ler_pagina(ArvoreB *arvore, int numero, PaginaB *pagina)
{

    if (arvore == NULL || arvore->arquivo == NULL || pagina == NULL || numero < 0) {
        return false;
    }

    if (fseek(arvore->arquivo, offset_pagina(numero), SEEK_SET) != 0) {
        return false;
    }

    return fread(pagina, sizeof(PaginaB), 1, arvore->arquivo) == 1;
}

bool btree_escrever_pagina(
    ArvoreB *arvore,
    int numero,
    const PaginaB *pagina
)
{

    if (arvore == NULL || arvore->arquivo == NULL || pagina == NULL || numero < 0) {
        return false;
    }

    if (fseek(arvore->arquivo, offset_pagina(numero), SEEK_SET) != 0) {
        return false;
    }

    if (fwrite(pagina, sizeof(PaginaB), 1, arvore->arquivo) != 1) {
        return false;
    }

    fflush(arvore->arquivo);
    return true;
}

int btree_alocar_pagina(ArvoreB *arvore, const PaginaB *pagina)
{
    if (arvore == NULL || arvore->arquivo == NULL || pagina == NULL) {
        return PAGINA_NULA;
    }

    int numero = arvore->cabecalho.proxima_pagina;
    arvore->cabecalho.proxima_pagina++;

    if (!btree_escrever_pagina(arvore, numero, pagina)) {
        return PAGINA_NULA;
    }

    if (!salvar_cabecalho(arvore)) {
        return PAGINA_NULA;
    }

    return numero;
}

/* localiza a posicao*/

static int encontrar_posicao(const PaginaB *pagina, int chave)
{

    int i = 0;
    while (i < pagina->quantidade && chave > pagina->chaves[i])
    {
        i = i + 1;
    }
    return i;

}

/*insercao em pagina sem overflow*/

static bool inserir_na_pagina_sem_overflow(
    PaginaB *pagina,
    int posicao,
    int chave,
    int64_t offset_dados,
    int filho_direito
)
{
    if (pagina->quantidade >= MAX_CHAVES)
    {
        return false;
    }

    /* abrir espaço nas chaves: de TRÁS PARA FRENTE, até a posição */
    for (int i = pagina->quantidade - 1; i >= posicao; i--)
    {
        pagina->chaves[i+1] = pagina->chaves[i];
        pagina->offsets_dados[i+1] = pagina->offsets_dados[i];
    }

    /* abrir espaço nos filhos: o novo filho entra em posicao+1 */
    for (int i = pagina->quantidade; i >= posicao + 1; i--)
    {
        pagina->filhos[i+1] = pagina->filhos[i];
    }

    pagina->chaves[posicao] = chave;
    pagina->offsets_dados[posicao] = offset_dados;
    pagina->filhos[posicao+1] = filho_direito;
    pagina->quantidade = pagina->quantidade + 1;

    return true;
}

/* split*/

static Promocao dividir_e_inserir(
    ArvoreB *arvore,
    int numero_pagina,
    PaginaB *pagina,
    int posicao,
    int chave,
    int64_t offset_dados,
    int filho_direito
)
{
    Promocao resultado = {
        .promoveu = false,
        .chave = 0,
        .offset_dados = -1,
        .nova_pagina_direita = PAGINA_NULA
    };

    int chaves_temp[MAX_CHAVES+1];
    int64_t offsets_temp[MAX_CHAVES+1];
    int filhos_temp[MAX_FILHOS+1];
    bool folha = pagina->folha;
    int meio = ORDEM; /*  */


    for (int i = 0; i < posicao; i++)
    {
        chaves_temp[i] = pagina->chaves[i];
        offsets_temp[i] = pagina->offsets_dados[i];
    }

    chaves_temp[posicao] = chave;
    offsets_temp [posicao] = offset_dados;

    for (int i = posicao; i < pagina->quantidade; i++)
    {
        chaves_temp[i+1] = pagina->chaves[i];
        offsets_temp[i+1] = pagina->offsets_dados[i];
    }
    
    for (int i = 0; i <= posicao; i++)
    {
        filhos_temp[i] = pagina->filhos[i];
    }
    filhos_temp[posicao+1] = filho_direito;

    for (int i = posicao + 1; i <= pagina->quantidade; i++)
    {
        filhos_temp[i+1] = pagina->filhos[i]; 
    }
    /* pagina esquerda */

    pagina_inicializar(pagina,folha);
    pagina->quantidade = meio;

    for (int i = 0; i < meio; i++)
    {
        pagina->chaves[i] = chaves_temp[i];
        pagina->offsets_dados[i] = offsets_temp [i];

    }
    
    if (!folha)
    {
        for (int i = 0; i <= meio; i++)
        {
            pagina->filhos[i] = filhos_temp [i];
        }
        
    }
    
    btree_escrever_pagina (arvore, numero_pagina, pagina);
    /* Página direita: nova página, alocada em indice.dat. */

    PaginaB pagina_direita; 
    pagina_inicializar(&pagina_direita, folha);
    pagina_direita.quantidade = MAX_CHAVES - meio;

    for (int i = 0; i < pagina_direita.quantidade; i++)
    {
        pagina_direita.chaves[i] = chaves_temp [meio+1+i];
        pagina_direita.offsets_dados[i] = offsets_temp[meio+1+i];
    }
    if (!folha)
    {   
    for (int i = 0; i <= pagina_direita.quantidade; i++)
    {
        pagina_direita.filhos[i] = filhos_temp[meio+1+i];
    }
    }

    int numero_direita = btree_alocar_pagina(arvore,&pagina_direita);
    
    if (numero_direita == PAGINA_NULA)
    {
        return resultado;
    }
    resultado.promoveu = true;
    resultado.chave = chaves_temp[meio];
    resultado.offset_dados = offsets_temp[meio];
    resultado.nova_pagina_direita = numero_direita; 

    return resultado;
}

/*insercao recursiva*/

static Promocao inserir_recursivo (ArvoreB *arvore,int numero_pagina, int chave,int64_t offset_dados){
    Promocao resultado = {
        .promoveu = false,
        .chave = 0,
        .offset_dados = -1,
        .nova_pagina_direita = PAGINA_NULA
    };

    PaginaB pagina;
    int posicao;

    if (!btree_ler_pagina(arvore, numero_pagina, &pagina))
    {
        return resultado;
    }

    posicao = encontrar_posicao(&pagina, chave);

    /* chave duplicada */

    if (posicao < pagina.quantidade && pagina.chaves[posicao] == chave)
    {
        return resultado;
    }

    /* Pagina é folha */

    if (pagina.folha)
    {
        if (pagina.quantidade < MAX_CHAVES)
        {
            inserir_na_pagina_sem_overflow(&pagina, posicao, chave, offset_dados, PAGINA_NULA);
            btree_escrever_pagina(arvore, numero_pagina, &pagina);
            return resultado;
        }

        return dividir_e_inserir(arvore, numero_pagina, &pagina, posicao, chave, offset_dados, PAGINA_NULA);
    }

    /* Pagina interna: desce ao filho correto */

    int numeroFilho = pagina.filhos[posicao];
    Promocao promocao = inserir_recursivo(arvore, numeroFilho, chave, offset_dados);

    /* Filho não fez split */

    if (promocao.promoveu == false)
    {
        return resultado;
    }

    /* Filho fez split: inserir a promoção no pai */

    posicao = encontrar_posicao(&pagina, promocao.chave);

    if (pagina.quantidade < MAX_CHAVES)
    {
        inserir_na_pagina_sem_overflow(&pagina, posicao,promocao.chave, promocao.offset_dados,promocao.nova_pagina_direita);
        btree_escrever_pagina(arvore, numero_pagina, &pagina);
        return resultado;
    }

    return dividir_e_inserir(arvore, numero_pagina, &pagina, posicao,promocao.chave, promocao.offset_dados, promocao.nova_pagina_direita);
}

/*busca */

bool btree_buscar(
    ArvoreB *arvore,
    int chave,
    int64_t *offset_dados
)
{
    if (arvore == NULL || offset_dados == NULL)
    {
        return false;
    }

    int numeroPag = arvore->cabecalho.raiz;
    PaginaB pagina;

    while (numeroPag != PAGINA_NULA)
    {
        if (!btree_ler_pagina(arvore, numeroPag, &pagina))
        {
            return false;
        }

        int posicao = encontrar_posicao(&pagina, chave);

        if (posicao < pagina.quantidade && pagina.chaves[posicao] == chave)
        {
            *offset_dados = pagina.offsets_dados[posicao];
            return true;
        }

        if (pagina.folha)
        {
            return false;
        }

        numeroPag = pagina.filhos[posicao];
    }

    return false;
}

/* insercao publica*/

bool btree_inserir(
    ArvoreB *arvore,
    int chave,
    int64_t offset_dados
)
{
    if (arvore == NULL || arvore->arquivo == NULL)
    {
        return false;
    }

    /* chave duplicada não é permitida */
    int64_t existente;
    if (btree_buscar(arvore, chave, &existente))
    {
        return false;
    }

    /* árvore vazia: a primeira folha é também a raiz */
    if (arvore->cabecalho.raiz == PAGINA_NULA)
    {
        PaginaB pagina;
        pagina_inicializar(&pagina, true);
        pagina.quantidade = 1;
        pagina.chaves[0] = chave;
        pagina.offsets_dados[0] = offset_dados;
        int numero = btree_alocar_pagina(arvore, &pagina);

        if (numero == PAGINA_NULA)
        {
            return false;
        }

        arvore->cabecalho.raiz = numero;
        return salvar_cabecalho(arvore);
    }

    /* árvore não vazia: desce a partir da raiz */
    int raiz_antiga = arvore->cabecalho.raiz;
    Promocao promocao = inserir_recursivo(arvore, raiz_antiga, chave, offset_dados);

    if (promocao.promoveu == false)
    {
        return true;
    }

    /* a raiz foi dividida: cria nova raiz (a altura aumenta) */
    PaginaB nova_raiz;
    pagina_inicializar(&nova_raiz, false);
    nova_raiz.quantidade = 1;
    nova_raiz.chaves[0] = promocao.chave;
    nova_raiz.offsets_dados[0] = promocao.offset_dados;
    nova_raiz.filhos[0] = raiz_antiga;
    nova_raiz.filhos[1] = promocao.nova_pagina_direita;

    int numero_nova_raiz = btree_alocar_pagina(arvore, &nova_raiz);

    if (numero_nova_raiz == PAGINA_NULA)
    {
        return false;
    }

    arvore->cabecalho.raiz = numero_nova_raiz;
    return salvar_cabecalho(arvore);
}


static void redistribuir_com_esquerdo( PaginaB *pai,int posicao,PaginaB *filho,PaginaB *esq){

    for (int i = filho->quantidade-1; i >= 0; i--)
    {
        filho->chaves[i+1] = filho->chaves[i];
        filho->offsets_dados[i+1] = filho->offsets_dados[i];
    }

    if (!filho->folha)
    {
        for (int i = filho->quantidade; i >= 0; i--)
        {
            filho->filhos[i+1] = filho->filhos[i];
        }
        filho->filhos[0] = esq->filhos[esq->quantidade];
    }

    filho->chaves[0] = pai->chaves[posicao-1];
    filho->offsets_dados[0] = pai->offsets_dados[posicao-1];
    filho->quantidade++;

    pai->chaves[posicao-1] = esq->chaves[esq->quantidade-1];
    pai->offsets_dados[posicao-1] = esq->offsets_dados[esq->quantidade-1];

    esq->quantidade--;
}

static void redistribuir_com_direito(PaginaB *pai, int posicao, PaginaB *filho,PaginaB *dir){

    filho->chaves[filho->quantidade] = pai->chaves[posicao];
    filho->offsets_dados[filho->quantidade] = pai->offsets_dados[posicao];

    if (!filho->folha)
    {
        filho->filhos[filho->quantidade+1] = dir->filhos[0];
    }
    filho->quantidade++;

    pai->chaves[posicao] = dir->chaves[0];
    pai->offsets_dados[posicao] = dir->offsets_dados[0];

    for (int i = 0; i < dir->quantidade - 1; i++)
    {
        dir->chaves[i] = dir->chaves[i+1];
        dir->offsets_dados[i] = dir->offsets_dados[i+1];
    }

    if (!dir->folha)
    {
        for (int i = 0; i < dir->quantidade; i++)
        {
            dir->filhos[i] = dir->filhos[i+1];
        }
    }

    dir->quantidade--;
}

static void concatenar_com_irmao(PaginaB *esquerda, PaginaB *direita, PaginaB *pai, int sep)
{


    esquerda->chaves[esquerda->quantidade] = pai->chaves[sep];
    esquerda->offsets_dados[esquerda->quantidade] = pai->offsets_dados[sep];

    for (int i = 0; i < direita->quantidade; i++)
    {
        esquerda->chaves[esquerda->quantidade +1+i] = direita->chaves[i];
        esquerda->offsets_dados[esquerda->quantidade +1+i] =direita->offsets_dados[i];
    }

    if (!esquerda->folha)
    {
        for (int i = 0; i <= direita->quantidade; i++)
        {
            esquerda->filhos[esquerda->quantidade +1+i] = direita->filhos[i];
        }
    }

    esquerda->quantidade = esquerda->quantidade +1+direita->quantidade;

  

    for (int i = sep; i < pai->quantidade - 1; i++)
    {
        pai->chaves[i] = pai->chaves[i+1];
        pai->offsets_dados[i] = pai->offsets_dados[i+1];        /*  <---tira do pai o separador e o ponteiro para a pagina direita */
    }

    for (int i = sep+1; i < pai->quantidade; i++)
    {
        pai->filhos[i] = pai->filhos[i+1];
    }

    pai->quantidade--;
    pai->chaves[pai->quantidade] = 0;
    pai->offsets_dados[pai->quantidade] = -1;
    pai->filhos[pai->quantidade+1] = PAGINA_NULA;
}

static bool tratar_underflow(ArvoreB *arvore,PaginaB *pai,int posicao){

    PaginaB filho, esq, dir;
    int num_filho = pai->filhos[posicao];
    int num_esq = PAGINA_NULA;
    int num_dir = PAGINA_NULA;

    if (!btree_ler_pagina(arvore, num_filho, &filho))
    {
        return false;
    }

    bool tem_esq = (posicao > 0);
    bool tem_dir = (posicao < pai->quantidade);

    if (tem_esq)
    {
        num_esq = pai->filhos[posicao-1];

        if (!btree_ler_pagina(arvore, num_esq, &esq))
        {
            return false;
        }
    }

    if (tem_dir)
    {
        num_dir = pai->filhos[posicao+1];

        if (!btree_ler_pagina(arvore, num_dir, &dir))
        {
            return false;
        }
    }

    if (tem_esq && esq.quantidade > ORDEM)
    {
        redistribuir_com_esquerdo(pai, posicao, &filho, &esq);
        btree_escrever_pagina(arvore, num_esq, &esq);
        btree_escrever_pagina(arvore, num_filho, &filho);
    }
    else if (tem_dir && dir.quantidade > ORDEM)
    {
        redistribuir_com_direito(pai, posicao, &filho, &dir);
        btree_escrever_pagina(arvore, num_dir, &dir);
        btree_escrever_pagina(arvore, num_filho, &filho);
    }
    else if (tem_esq)
    {
        /* junta com o irmao esquerdo */
        concatenar_com_irmao(&esq, &filho, pai, posicao - 1);
        btree_escrever_pagina(arvore, num_esq, &esq);
    }
    else
    {
        /* nao tem esquerdo -> junta com o direito*/
        concatenar_com_irmao(&filho, &dir, pai, posicao);
        btree_escrever_pagina(arvore, num_filho, &filho);
    }

    return true;
}

/* remover recursivo*/

/* devolve true se a página ficou em underflow (menos de ORDEM chaves) */
static bool remover_recursivo(ArvoreB *arvore, int numero_pagina, int chave, bool *achou){

    PaginaB pagina;

    if (!btree_ler_pagina(arvore, numero_pagina, &pagina))
    {
        return false;
    }

    int posicao = encontrar_posicao (&pagina, chave);
    bool tem_chave = (posicao < pagina.quantidade && pagina.chaves[posicao] == chave);

    /* ---------- caso 1: folha ---------- */
    if (pagina.folha)
    {
        if (!tem_chave)
        {
            return false;       /* chave não existe: *achou continua false */
        }

        *achou = true;

        for (int i = posicao; i < pagina.quantidade - 1 ; i++)
        {
            pagina.chaves[i] = pagina.chaves [i+1];
            pagina.offsets_dados[i] = pagina.offsets_dados[i+1];
        }
        pagina.quantidade --;
        pagina.chaves[pagina.quantidade] = 0;
        pagina.offsets_dados[pagina.quantidade] = -1;

        btree_escrever_pagina(arvore, numero_pagina, &pagina);

        return pagina.quantidade < ORDEM;
    }

    /* ---------- caso 2: página interna ---------- */
    if (tem_chave)
    {
        /* troca a chave pelo PREDECESSOR (maior chave da subárvore esquerda) */
        *achou = true;

        PaginaB aux;
        int numero_aux = pagina.filhos[posicao];

        if (!btree_ler_pagina(arvore,numero_aux, &aux))
        {
            return false;
        }

        while (!aux.folha)
        {
            numero_aux = aux.filhos[aux.quantidade];

            if (!btree_ler_pagina(arvore, numero_aux, &aux))
            {
                return false;
            }
        }

        pagina.chaves[posicao] = aux.chaves [aux.quantidade-1];
        pagina.offsets_dados[posicao] = aux.offsets_dados [aux.quantidade-1];
        btree_escrever_pagina (arvore, numero_pagina, &pagina);

        /* agora o que precisa sair da folha é o predecessor */
        chave = pagina.chaves [posicao];
    }

    /* desce no filho (o predecessor, se a chave estava nesta página) */
    bool achou_filho = false;
    bool filho_underflow = remover_recursivo(arvore, pagina.filhos[posicao], chave, &achou_filho);

    if (!tem_chave)
    {
        *achou = achou_filho;
    }

    if (!filho_underflow)
    {
        return false;
    }

    /* o filho ficou com poucas chaves: redistribui ou concatena */
    if (!tratar_underflow(arvore, &pagina, posicao))
    {
        return false;
    }

    btree_escrever_pagina(arvore, numero_pagina, &pagina);

    /* a concatenação tirou uma chave deste nó: o underflow pode subir */
    return pagina.quantidade < ORDEM;
}
bool btree_remover(ArvoreB *arvore,int chave){

    /* caso a - chave esta na folha */

    if (arvore == NULL || arvore->arquivo == NULL || arvore->cabecalho.raiz == PAGINA_NULA)
    {
        return false;
    }
    
    bool achou = false;

    remover_recursivo(arvore,arvore->cabecalho.raiz, chave, &achou);

    if (!achou)
    {
        return false;
    }
    
    /* caso especial da raiz */

    PaginaB raiz;
    if (!btree_ler_pagina(arvore, arvore->cabecalho.raiz, &raiz))
    {
        return false;
    }
    
    if (raiz.quantidade == 0)
    {
        if(raiz.folha){
            arvore->cabecalho.raiz = PAGINA_NULA;
        }
        else
            /* o unico filho vira a raiz */
            arvore->cabecalho.raiz = raiz.filhos[0];

        salvar_cabecalho(arvore);
    }

    return true;
    
}

/*impressao*/

static void imprimir_recursivo(
    ArvoreB *arvore,
    int numero_pagina
)
{
    if (numero_pagina == PAGINA_NULA) {
        return;
    }

    PaginaB pagina;

    if (!btree_ler_pagina(arvore, numero_pagina, &pagina)) {
        return;
    }

    printf("Pagina %d%s\n", numero_pagina,
           numero_pagina == arvore->cabecalho.raiz ? " (raiz)" : "");
    printf("Quantidade: %d\n", pagina.quantidade);

    printf("Chaves: [");
    for (int i = 0; i < pagina.quantidade; i++) {
        if (i > 0) {
            printf(" ");
        }
        printf("%d", pagina.chaves[i]);
    }
    printf("]\n");

    if (pagina.folha) {
        printf("Folha\n\n");
        return;
    }

    printf("Filhos: [");
    for (int i = 0; i <= pagina.quantidade; i++) {
        if (i > 0) {
            printf(" ");
        }
        printf("%d", pagina.filhos[i]);
    }
    printf("]\n\n");

    /* depois de imprimir esta página, imprime cada filho */
    for (int i = 0; i <= pagina.quantidade; i++) {
        imprimir_recursivo(arvore, pagina.filhos[i]);
    }
}

void btree_imprimir(ArvoreB *arvore)
{
    if (arvore->cabecalho.raiz == PAGINA_NULA) {
        printf("(arvore vazia)\n");
        return;
    }

    printf("Raiz: pagina %d\n\n", arvore->cabecalho.raiz);
    imprimir_recursivo(arvore, arvore->cabecalho.raiz);
}

/* verifica as propriedades da Árvore B (usado nos testes) */
static int verificar_rec(ArvoreB *arvore, int num, bool eh_raiz, long long lo, long long hi,
                         int *total)
{
    PaginaB p;
    if (!btree_ler_pagina(arvore, num, &p))
        return -1;
    if (p.quantidade > MAX_CHAVES || p.quantidade < (eh_raiz ? 1 : ORDEM))
        return -1;

    for (int i = 0; i < p.quantidade; i++)
    {
        if (p.chaves[i] <= lo || p.chaves[i] >= hi)
            return -1;
        if (i > 0 && p.chaves[i] <= p.chaves[i - 1])
            return -1;
    }
    *total += p.quantidade;
    if (p.folha)
        return 1;

    int prof = -2;
    for (int i = 0; i <= p.quantidade; i++)
    {
        if (p.filhos[i] == PAGINA_NULA)
            return -1;
        long long l = (i == 0) ? lo : p.chaves[i - 1];
        long long h = (i == p.quantidade) ? hi : p.chaves[i];
        int d = verificar_rec(arvore, p.filhos[i], false, l, h, total);
        if (d < 0)
            return -1;
        if (prof == -2)
            prof = d;
        else if (prof != d)
            return -1; /* folhas em níveis diferentes */
    }
    return prof + 1;
}

bool btree_verificar(ArvoreB *arvore, int *total_chaves, int *altura)
{
    int total = 0;
    if (arvore->cabecalho.raiz == PAGINA_NULA)
    {
        if (total_chaves)
            *total_chaves = 0;
        if (altura)
            *altura = 0;
        return true;
    }
    int h = verificar_rec(arvore, arvore->cabecalho.raiz, true, (long long)INT_MIN - 1,
    (long long)INT_MAX + 1, &total);
    if (h < 0)
        return false;
    if (total_chaves)
        *total_chaves = total;
    if (altura)
        *altura = h;
    return true;
}