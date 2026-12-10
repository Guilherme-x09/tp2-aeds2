#!/bin/sh
# Executa todos os roteiros de teste (rode a partir da pasta btree/):
#     sh tests/rodar_roteiros.sh
# Os bancos de teste (t_*.dat / t_*.idx) sao apagados antes de comecar.
rm -f t_*.dat t_*.idx
make -s || exit 1
for r in insercao busca_update remocao persistencia_1 persistencia_2; do
    echo "=============== roteiro_$r.txt ==============="
    ./mini_banco --eco < tests/roteiro_$r.txt
done
rm -f t_*.dat t_*.idx
