#!/bin/bash
# Run from inside the M2 folder:  bash run.sh
cd "$(dirname "$0")"
gcc -Wall -Wextra -o ex2_srv.out ex2_srv.c    || exit 1
gcc -Wall -Wextra -o ex2_client.out ex2_client.c || exit 1

rm -f to_srv to_client_*
./ex2_srv.out &
SRV_PID=$!
sleep 0.3
echo "Server PID: $SRV_PID"

./ex2_client.out $SRV_PID 70 2 30   # expected: 40
./ex2_client.out $SRV_PID 10 4 0    # expected: division by zero error
./ex2_client.out $SRV_PID 6 3 7     # expected: 42
./ex2_client.out $SRV_PID 5 1 9     # expected: 14

kill $SRV_PID
