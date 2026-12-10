# Trabalho Prático 2 — Mini Banco de Dados com Árvore B

**Universidade Federal de Viçosa — Campus Florestal — Ciência da Computação**

| | |
|---|---|
| **Disciplina** | Algoritmos e Estruturas de Dados II |
| **Professor** | Lucas Bragança da Silva |
| **Aluno** | Guilherme ximenes Silva|
| **Matrícula** | 5927 |
| **Trabalho** | TP2 — Mini Banco de Dados com Árvore B (trabalho individual) |

Mini banco de dados **persistente em arquivo**, escrito em C (C11), que usa uma **Árvore B de ordem 2** como índice
(cada página tem de 2 a 4 chaves; a raiz pode ter de 1 a 4). Os comandos são digitados no terminal em um pseudo-SQL simples.

## Como funciona

Cada banco é formado por dois arquivos:

| Arquivo | Conteúdo |
|---|---|
| `<nome>.dat` | registros completos (tamanho fixo de 108 bytes: `id`, `nome`, `curso`, `ativo`) |
| `<nome>.idx` | cabeçalho (`raiz`, `proxima_pagina`) + páginas da Árvore B (80 bytes cada) |

A Árvore B associa cada `id` ao **offset** do registro no `.dat`. `SELECT`, `UPDATE` e `DELETE` localizam o registro
descendo a árvore, sem busca sequencial. Só o `LIST` lê o `.dat` do início ao fim.
A remoção no `.dat` é lógica (`ativo = 0`); no índice a chave é removida de fato (com redistribuição/concatenação).

## Compilação

Requisitos: `gcc` e `make`.

```bash
make            # gera o executável ./mini_banco
make test       # compila e roda os testes automáticos da Árvore B
make clean      # apaga o executável e os arquivos .dat e .idx
```

Compilação manual (equivalente ao `make`):

```bash
gcc -std=c11 -Wall -Wextra -Wpedantic -Iinclude src/btree.c src/banco.c src/main.c -o mini_banco
```

## Execução

```bash
./mini_banco                 # inicia sem banco aberto (use CREATE ou OPEN)
./mini_banco alunos          # reabre o banco "alunos" (alunos.dat + alunos.idx), que já deve existir
./mini_banco --eco < tests/demo_insercao.txt   # executa um script de comandos, repetindo cada comando na tela
```

Os arquivos `.dat` e `.idx` são criados na pasta em que o programa é executado.

## Comandos disponíveis

| Comando | Descrição |
|---|---|
| `CREATE <nome>` | cria `<nome>.dat` e `<nome>.idx` com Árvore B vazia. Se o banco já existir, ele apenas é aberto (nada é apagado) |
| `OPEN <nome>` | abre um banco existente |
| `INSERT <id> "<nome>" "<curso>"` | insere um registro; recusa `id` repetido |
| `SELECT <id>` | busca pela Árvore B e mostra o registro e seu offset no `.dat` |
| `UPDATE <id> "<novo_nome>" "<novo_curso>"` | altera nome e curso (o `id` nunca muda); se o `id` não existe, nada é alterado |
| `DELETE <id>` | remove a chave da Árvore B e marca o registro como removido (`ativo = 0`) |
| `LIST` | lista os registros ativos lendo o `.dat` sequencialmente |
| `SHOW INDEX` | mostra a Árvore B: página, quantidade de chaves, chaves, filhos ou `Folha` |
| `EXIT` | grava o cabeçalho do índice e encerra |

Observações: os nomes dos comandos não diferenciam maiúsculas de minúsculas; textos com espaços devem ficar entre aspas;
linhas que começam com `#` são comentários (úteis em scripts).

## Descrição dos arquivos

```text
.
├── include/
│   ├── btree.h        estruturas (PaginaB, CabecalhoIndice, Promocao, ArvoreB) e funções da árvore
│   └── banco.h        registro de aluno e funções do arquivo de dados
├── src/
│   ├── btree.c        Árvore B em arquivo: busca, inserção (split e promoção),
│   │                  remoção (redistribuição e concatenação), exibição
│   ├── banco.c        arquivo de dados .dat (inserir, ler, atualizar, remover logicamente, listar)
│   └── main.c         interpretador do pseudo-SQL e laço principal
├── tests/
│   ├── test_btree.c   testes automáticos (make test)
│   └── demo_*.txt     scripts de demonstração (inserção, remoção, sessões com persistência)
├── Makefile
└── README.md
```

## Exemplo de utilização

```text
$ ./mini_banco
mini_banco> CREATE alunos
banco 'alunos' criado (alunos.dat e alunos.idx)
mini_banco> INSERT 10 "Ana" "Computacao"
registro 10 inserido (offset 0 no .dat)
mini_banco> INSERT 30 "Carlos" "Engenharia"
registro 30 inserido (offset 108 no .dat)
mini_banco> INSERT 20 "Bruno" "Computacao"
registro 20 inserido (offset 216 no .dat)
mini_banco> SELECT 20
ID: 20 | Nome: Bruno | Curso: Computacao (offset 216)
mini_banco> UPDATE 20 "Bruno Silva" "Sistemas"
registro 20 atualizado
mini_banco> DELETE 30
registro 30 removido
mini_banco> SHOW INDEX
Raiz: pagina 0

Pagina 0 (raiz)
Quantidade: 2
Chaves: [10 20]
Folha

mini_banco> EXIT
```

Segunda execução (os dados continuam disponíveis):

```text
$ ./mini_banco alunos
mini_banco> SELECT 20
ID: 20 | Nome: Bruno Silva | Curso: Sistemas (offset 216)
mini_banco> LIST
ID: 10 | Nome: Ana | Curso: Computacao
ID: 20 | Nome: Bruno Silva | Curso: Sistemas
mini_banco> EXIT
```

## Testes

`make test` executa `tests/test_btree.c`, que faz inserções e remoções (crescentes, decrescentes e 20 000 operações aleatórias)
e, **depois de cada operação**, confere todas as propriedades da Árvore B (chaves ordenadas, mínimo e máximo de chaves por página,
folhas no mesmo nível, limites de cada subárvore). Também fecha e reabre o índice para testar a persistência.

Os scripts em `tests/` mostram os casos pedidos no roteiro:

| Script | Casos demonstrados |
|---|---|
| `demo_insercao.txt` | inserção sem overflow, split, promoção, split da raiz, propagação do split, aumento da altura, id duplicado |
| `demo_remocao.txt` | remoção simples, redistribuição, concatenação, chave em página interna (predecessor), underflow no pai, propagação, redução da altura |
| `demo_sessao1.txt` + `demo_sessao2.txt` | CREATE, INSERT, SELECT, UPDATE (existente e inexistente), DELETE, LIST, SHOW INDEX e persistência |

Rode a sessão 1 antes da 2: `./mini_banco --eco < tests/demo_sessao1.txt` e depois `./mini_banco --eco alunos < tests/demo_sessao2.txt`.

## Limitações

- Uma única tabela de alunos, com `id` inteiro único e imutável.
- Páginas liberadas por concatenação não são reaproveitadas no `.idx`, e o `.dat` não é compactado após remoções.
- Sem transações nem concorrência (conforme o roteiro).