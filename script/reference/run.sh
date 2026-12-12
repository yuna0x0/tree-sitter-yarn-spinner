#!/bin/sh
# Compare this grammar with the Yarn Spinner parsers. usage: run.sh [SEED]
set -eu
cd "$(dirname "$0")"
seed=${1:-1}

./setup.sh
rm -rf work/corpus work/mutated work/soup
python3 generate.py corpus work/corpus
python3 generate.py mutate work/mutated 2000 "$seed" work/corpus work/YarnSpinner
python3 generate.py soup work/soup 3000 "$seed"

status=0
python3 compare.py differences work/corpus work/YarnSpinner work/mutated work/soup || status=1
python3 markup_check.py 5000 "$seed" || status=1
exit $status
