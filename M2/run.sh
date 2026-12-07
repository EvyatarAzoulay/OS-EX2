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

run_client $SRV_PID 70 2 30     # expected: 40            (70 - 30)
run_client $SRV_PID 70 1 30     # expected: 100           (70 + 30)
run_client $SRV_PID 70 3 30     # expected: 2100          (70 * 30)
run_client $SRV_PID 70 4 7      # expected: 10            (70 / 7)
run_client $SRV_PID 10 4 0      # expected: division by zero error
run_client 999999 70 2 30       # expected: kill() fails - no such server PID

echo "=== Leftover temp files (should be none) ==="
ls -la to_srv to_client_* 2>/dev/null || echo "(none - clean)"
echo

echo "=== Stopping server ==="
echo "+ kill $SRV_PID"
kill $SRV_PID
wait $SRV_PID 2>/dev/null
