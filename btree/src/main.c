#include "../include/banco.h"
#include "../include/btree.h"
#include <ctype.h>
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* trabalho pratico aeds 2 -  */
/* Mini banco de dados com Árvore B (pseudo-SQL)*/


typedef struct
{
    bool aberto;
    ArquivoDados dados;
    ArvoreB indice;
} Banco;

/*funcoes auxiliares*/

/* pula os espaços e devolve o ponteiro para o próximo caractere útil */
static const char *pular_espacos(const char *p)
{
    while (*p == ' ' || *p == '\t')
    {
        p++;
    }
    return p;
}

/* le uma palavra (ate o proximo espaco) para o destino */
static const char *ler_palavra(const char *p, char *destino, size_t tamanho)
{
    size_t n = 0;

    p = pular_espacos(p);

    while (*p != '\0' && *p != ' ' && *p != '\t')
    {
        if (n+1 < tamanho)
        {
            destino[n++] = *p;
        }
        p++;
    }

    destino[n] = '\0';
    return p;
}

/* le um texto entre aspas: "Maria Silva" e devolve NULL se nao tiver aspas ou se o texto nao couber em "destino"*/
static const char *ler_texto_aspas(const char *p, char *destino, size_t tamanho)
{
    size_t n = 0;

    p = pular_espacos(p);

    if (*p != '"')
    {
        return NULL;
    }
    p++; /* pula a aspa de abertura */

    while (*p != '\0' && *p != '"')
    {
        if (n + 1 >= tamanho)
        {
            return NULL; /*texto muito grande*/
        }
        destino[n++] = *p;
        p++;
    }

    if (*p != '"')
    {
        return NULL; /*faltou fechar a aspas*/
    }

    destino[n] = '\0';
    return p + 1;
}

static bool converter_inteiro(const char *texto, int *valor)
{
    char *fim;
    long numero;
    if (texto[0] == '\0')
    {
        return false;
    }
    numero = strtol(texto, &fim, 10);
    if (*fim != '\0')
    {
        return false;
    }
    *valor = (int)numero;
    return true;
}

static bool nome_valido(const char *nome)
{
    if (nome[0] == '\0')
    {
        return false;
    }

    for (int i = 0; nome[i] != '\0'; i++)
    {
        if (!isalnum((unsigned char)nome[i]) && nome[i] != '_' && nome[i] != '-')
        {
            return false;
        }
    }
    return true;
}

/*abrir ou fechar o banco*/

static void fechar_banco(Banco *banco)
{
    if (banco->aberto)
    {
        btree_fechar(&banco->indice); /* grava o cabecalho */
        dados_fechar(&banco->dados);
        banco->aberto = false;
    }
}

/*criar = true  -> CREATE: se o banco já existe, apenas ABRE (não apaga nada)
criar = false -> OPEN: só abre; falha se o banco não existe*/
static void abrir_banco(Banco *banco, const char *nome, bool criar)
{
    char arq_dados[128];
    char arq_indice[128];

    if (!nome_valido(nome) || strlen(nome) > 100)
    {
        printf("nome de banco e invalido (use apenas letras, numeros, _ ou -)\n");
        return;
    }

    snprintf(arq_dados, sizeof(arq_dados), "%s.dat", nome);
    snprintf(arq_indice, sizeof(arq_indice), "%s.idx", nome);

    fechar_banco(banco);

    FILE *teste = fopen(arq_indice, "rb");
    bool existe = (teste != NULL);
    if (teste != NULL)
    {
        fclose(teste);
    }

    if (!existe && !criar)
    {
        printf("banco '%s' nao existe. use CREATE %s\n", nome, nome);
        return;
    }

    if (!existe)
    {
        remove(arq_dados); /* nao deixa um .dat antigo sem indice */

        if (!btree_criar(arq_indice, &banco->indice))
        {
            printf("Erro ao criar o indice.\n");
            return;
        }
    }
    else if (!btree_abrir(arq_indice, &banco->indice))
    {
        printf("erro ao abrir o indice (arquivo invalido)\n");
        return;
    }

    if (!dados_abrir(arq_dados, &banco->dados))
    {
        printf("erro ao abrir o arquivo de dados\n");
        btree_fechar(&banco->indice);
        return;
    }

    banco->aberto = true;

    if (existe)
    {
        printf("banco '%s' ja existia: aberto (dados anteriores foram mantidos)\n\n", nome);
    }
    else
    {
        printf("banco '%s' criado (%s e %s)\n\n", nome, arq_dados, arq_indice);
    }
}

/* comandos*/

static void cmd_insert(Banco *banco, const char *args)
{
    Registro r;
    char token[32];
    int64_t offset;
    int64_t existente;

    memset(&r, 0, sizeof(r));

    args = ler_palavra(args, token, sizeof(token));

    if (!converter_inteiro(token, &r.id))
    {
        printf("Uso: INSERT <id> \"<nome>\" \"<curso>\"\n");
        return;
    }

    args = ler_texto_aspas(args, r.nome, sizeof(r.nome));
    if (args == NULL)
    {
        printf("nome ausente ou invalido (use aspas, max %zu caracteres).\n\n",
               sizeof(r.nome) - 1);
        return;
    }

    args = ler_texto_aspas(args, r.curso, sizeof(r.curso));
    if (args == NULL)
    {
        printf("curso ausente ou invalido (use aspas, max %zu caracteres).\n\n",
               sizeof(r.curso) - 1);
        return;
    }

    r.ativo = 1;

    /* verificar se a chave ja existe (usando a arvore B) */

    if (btree_buscar(&banco->indice, r.id, &existente))
    {
        printf("erro: ja existe um registro com  o mesmo id %d\n", r.id);
        return;
    }

    /*gravar o registro no .dat e obter o offset */

    if (!dados_inserir(&banco->dados, &r, &offset))
    {
        printf("erro ao gravar o registro no arquivo de dados\n");
        return;
    }

    /* inserir (chave, offset) na arvore B */

    if (!btree_inserir(&banco->indice, r.id, offset))
    {
        printf("erro ao inserir no indice\n");
        return;
    }

    printf("registro %d inserido (offset %" PRId64 " no .dat)\n", r.id, offset);
}

static void cmd_select(Banco *banco, const char *args)
{
    char token[32];
    int id;
    int64_t offset;
    Registro r;

    ler_palavra(args, token, sizeof(token));

    if (!converter_inteiro(token, &id))
    {
        printf("uso: SELECT <id>\n");
        return;
    }

    /* a busca é feita SOMENTE pela Árvore B */

    if (!btree_buscar(&banco->indice, id, &offset))
    {
        printf("registro com id %d nao encontrado\n", id);
        return;
    }

    if (!dados_ler(&banco->dados, offset, &r) || !r.ativo)
    {
        printf("registro com id %d invalido ou removido\n", id);
        return;
    }

    printf("ID: %d | Nome: %s | Curso: %s (offset %" PRId64 ")\n\n",
           r.id, r.nome, r.curso, offset);
}

static void cmd_update(Banco *banco, const char *args)
{
    char token[32];
    char nome[sizeof(((Registro *)0)->nome)];
    char curso[sizeof(((Registro *)0)->curso)];
    int id;
    int64_t offset;
    Registro r;
    

    args = ler_palavra(args, token, sizeof(token));

    if (!converter_inteiro(token, &id))
    {
        printf("uso: UPDATE <id> \"<novo_nome>\" \"<novo_curso>\"\n");
        return;
    }

    args = ler_texto_aspas(args, nome, sizeof(nome));
    if (args == NULL)
    {
        printf("novo nome ausente ou invalido (use aspas).\n");
        return;
    }

    args = ler_texto_aspas(args, curso, sizeof(curso));
    if (args == NULL)
    {
        printf("novo curso esta ausente ou invalido (use aspas)\n");
        return;
    }

    /*localiza pela Árvore B; 
     obter o offset */

    if (!btree_buscar(&banco->indice, id, &offset))
    {
        printf("registro com id %d nao encontrado. Nada foi alterado\n", id);
        return;
    }

    if (!dados_ler(&banco->dados, offset, &r) || !r.ativo)
    {
        printf("registro com id %d invalido ou removido\n", id);
        return;
    }

    /* altera apenas nome e curso (o id nunca muda) */

    strcpy(r.nome, nome);
    strcpy(r.curso, curso);

    if (!dados_atualizar(&banco->dados, offset, &r))
    {
        printf("erro ao gravar a atualizacao\n");
        return;
    }

    printf("registro %d atualizado\n", id);
}

static void cmd_delete(Banco *banco, const char *args)
{
    char token[32];
    int id;
    int64_t offset;

    ler_palavra(args, token, sizeof(token));

    if (!converter_inteiro(token, &id))
    {
        printf("uso: DELETE <id>\n");
        return;
    }

    /* 1. localizar a chave pela Árvore B */

    if (!btree_buscar(&banco->indice, id, &offset))
    {
        printf("registro com id %d nao encontrado\n\n", id);
        return;
    }

    /* 2. e 3. remover do índice (tratando underflow etc.) */

    if (!btree_remover(&banco->indice, id))
    {
        printf("erro ao remover do indice\n");
        return;
    }

    /* 4. remoção lógica no arquivo de dados: ativo = 0 */

    if (!dados_marcar_removido(&banco->dados, offset))
    {
        printf("rrro ao marcar o registro como removido\n");
        return;
    }

    printf("registro %d removido\n\n", id);
}
static void mostrar_comandos(void)
{
    printf("-----comandos----\n"
           "CREATE \n"
           "INSERT \n"
           "SELECT \n"
           "UPDATE \n"
           "DELETE \n"
           "LIST\n"
           "SHOW INDEX\n"
           "EXIT\n\n");
}

int main(int argc, char *argv[])
{
    Banco banco;
    char linha[512];
    bool eco = false; /* --eco: repete cada comando lido (útil com redirecionamento) */

    banco.aberto = false;

    /* ./mini_banco [--eco] [nome_do_banco] */

    for (int i = 1; i < argc; i++)
    {
        if (strcmp(argv[i], "--eco") == 0)
        {
            eco = true;
        }
        else
        {
            abrir_banco(&banco, argv[i], false);
        }
    }
    if (!eco)
    {
        mostrar_comandos();
    }

    while (1)
    {
        char comando[32];
        const char *args;

        printf("mini_banco> ");
        fflush(stdout);

        if (fgets(linha, sizeof(linha), stdin) == NULL)
        {
            printf("\n");
            break; /* fim da entrada (Ctrl+D ou fim do arquivo) */
        }

        linha[strcspn(linha, "\r\n")] = '\0';

        if (eco)
        {
            printf("%s\n", linha);
        }

        args = ler_palavra(linha, comando, sizeof(comando));

        if (comando[0] == '\0' || comando[0] == '#')
        {
            continue; /* linha vazia ou comentário */
        }

        for (int i = 0; comando[i] != '\0'; i++)
        {
            comando[i] = (char)toupper((unsigned char)comando[i]);
        }

        if (strcmp(comando, "EXIT") == 0)
        {
            break;
        }
        else if (strcmp(comando, "CREATE") == 0 || strcmp(comando, "OPEN") == 0)
        {
            char nome[128];
            ler_palavra(args, nome, sizeof(nome));

            if (nome[0] == '\0')
            {
                printf("uso: %s <nome>\n", comando);
            }
            else
            {
                abrir_banco(&banco, nome, strcmp(comando, "CREATE") == 0);
            }
        }
        else if (!banco.aberto)
        {
            printf("nenhum banco aberto. use CREATE <nome> primeiro\n");
        }
        else if (strcmp(comando, "INSERT") == 0)
        {
            cmd_insert(&banco, args);
        }
        else if (strcmp(comando, "SELECT") == 0)
        {
            cmd_select(&banco, args);
        }
        else if (strcmp(comando, "UPDATE") == 0)
        {
            cmd_update(&banco, args);
        }
        else if (strcmp(comando, "DELETE") == 0)
        {
            cmd_delete(&banco, args);
        }
        else if (strcmp(comando, "LIST") == 0)
        {
            dados_listar(&banco.dados);
        }
        else if (strcmp(comando, "SHOW") == 0)
        {
            char segunda[32];
            ler_palavra(args, segunda, sizeof(segunda));

            for (int i = 0; segunda[i] != '\0'; i++)
            {
                segunda[i] = (char)toupper((unsigned char)segunda[i]);
            }

            if (strcmp(segunda, "INDEX") == 0)
            {
                btree_imprimir(&banco.indice);
            }
            else
            {
                printf("uso: SHOW INDEX\n");
            }
        }
        else
        {
            printf("comando invalido: %s\n", comando);
        }
    }

    fechar_banco(&banco); /* garante que o cabeçalho do indice foi gravado certo*/
    return 0;
}