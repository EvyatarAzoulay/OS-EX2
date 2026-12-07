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

run_client $SRV_PID 17 1 25     # expected: 42            (17 + 25)
run_client $SRV_PID 90 2 37     # expected: 53            (90 - 37)
run_client $SRV_PID 8 3 9       # expected: 72            (8 * 9)
run_client $SRV_PID 81 4 9      # expected: 9             (81 / 9)
run_client $SRV_PID 12 4 0      # expected: division by zero error
run_client 424242 11 1 4        # expected: kill() fails - no such server PID

echo "=== Leftover temp files (should be none) ==="
ls -la to_srv to_client_* 2>/dev/null || echo "(none - clean)"
echo

echo "=== Stopping server ==="
echo "+ kill $SRV_PID"
kill $SRV_PID
wait $SRV_PID 2>/dev/null
