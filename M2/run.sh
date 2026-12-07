#!/bin/bash
# Run from inside the M2 folder:  bash run.sh
cd "$(dirname "$0")"

echo "=== Compiling ==="
echo "+ gcc -Wall -Wextra -o ex2_srv.out ex2_srv.c"
gcc -Wall -Wextra -o ex2_srv.out ex2_srv.c    || exit 1
echo "+ gcc -Wall -Wextra -o ex2_client.out ex2_client.c"
gcc -Wall -Wextra -o ex2_client.out ex2_client.c || exit 1
echo "Compilation OK."
echo

rm -f to_srv to_client_*

echo "=== Starting server ==="
echo "+ ./ex2_srv.out &"
./ex2_srv.out &
SRV_PID=$!
sleep 0.3
echo

run_client () {
    echo "=== Test: $* ==="
    echo "+ ./ex2_client.out $*"
    ./ex2_client.out "$@"
    echo "--- exit code: $? ---"
    echo
}

echo "############################################"
echo "# 1) The exact example from the assignment #"
echo "#    (server_pid 70 2 30  ->  expected 40)  #"
echo "############################################"
run_client $SRV_PID 70 2 30     # expected: 40   (70 - 30, per the assignment text)
echo

echo "############################################"
echo "# 2) All 4 operations, general values       #"
echo "############################################"
run_client $SRV_PID 17 1 25     # expected: 42   (17 + 25)   op 1 = add
run_client $SRV_PID 90 2 37     # expected: 53   (90 - 37)   op 2 = sub
run_client $SRV_PID 8 3 9       # expected: 72   (8 * 9)     op 3 = mul
run_client $SRV_PID 81 4 9      # expected: 9    (81 / 9)    op 4 = div
echo

echo "############################################"
echo "# 3) Error handling                         #"
echo "############################################"
run_client $SRV_PID 12 4 0      # expected: division by zero error
run_client 424242 11 1 4        # expected: kill() fails - no such server PID
echo "+ ./ex2_client.out $SRV_PID 70 2"
./ex2_client.out $SRV_PID 70 2   # expected: Usage error - missing 4th parameter
echo "--- exit code: $? ---"
echo

echo "############################################"
echo "# 4) Several clients concurrently            #"
echo "############################################"
CLIENT_PIDS=()
for i in 1 2 3 4 5; do
    ( ./ex2_client.out $SRV_PID $i 1 $((i * 10)) > /tmp/client_$i.out 2>&1 ) &
    CLIENT_PIDS+=($!)
done
wait "${CLIENT_PIDS[@]}"
for i in 1 2 3 4 5; do
    echo "client $i (value1=$i, add, value2=$((i*10))) -> $(cat /tmp/client_$i.out)  [expected $((i + i*10))]"
done
rm -f /tmp/client_*.out
echo

echo "=== Leftover temp files (should be none) ==="
ls -la to_srv to_client_* 2>/dev/null || echo "(none - clean)"
echo

echo "=== Stopping server ==="
echo "+ kill $SRV_PID"
kill $SRV_PID
wait $SRV_PID 2>/dev/null
