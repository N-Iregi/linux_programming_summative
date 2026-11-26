#!/bin/bash
# run_demo.sh - runs every test scenario from Part D
# Usage: ./run_demo.sh   (build server and client first)

PORT=8080
rm -f registrations.txt out_*.txt
./server $PORT > server.log 2>&1 &
SERVER_PID=$!
sleep 1

echo "##### TEST 1: successful authentication + event list + registration"
printf 'S1001\n101\n0\n' | ./client 127.0.0.1 $PORT

echo; echo "##### TEST 2: unsuccessful authentication (unknown student)"
printf 'X9999\n' | ./client 127.0.0.1 $PORT

echo; echo "##### TEST 3: same student registers for the same event twice"
printf 'S1001\n101\n0\n' | ./client 127.0.0.1 $PORT

echo; echo "##### TEST 4: unknown event ID and invalid input"
printf 'S1002\n999\nabc\n0\n' | ./client 127.0.0.1 $PORT

echo; echo "##### TEST 5: 8 clients connect, then ALL register for event 102"
echo "(capacity 4, so exactly 4 must succeed and 4 must be refused)"
for i in $(seq 2 9); do
	id=$(printf 'S%04d' $((1000 + i)))
	( echo "$id"; sleep 2; echo 102; sleep 1; echo 0 ) \
		| ./client 127.0.0.1 $PORT > out_a_$i.txt &
done
wait %2 %3 %4 %5 %6 %7 %8 %9 2>/dev/null
sleep 5
echo "Successful registrations: $(grep -h -c 'Registered for event 102' out_a_*.txt | paste -sd+ | bc)"
echo "Refused (event full):     $(grep -h -c 'is full' out_a_*.txt | paste -sd+ | bc)"

echo; echo "##### TEST 6: registering for a full event (event 102)"
printf 'S1010\n102\n0\n' | ./client 127.0.0.1 $PORT

echo; echo "##### TEST 7: 12 clients race for event 103 (capacity 6)"
for i in $(seq 1 12); do
	id=$(printf 'S%04d' $((1000 + i)))
	( echo "$id"; sleep 2; echo 103; sleep 1; echo 0 ) \
		| ./client 127.0.0.1 $PORT > out_b_$i.txt &
done
sleep 7
echo "Successful registrations: $(grep -h -c 'Registered for event 103' out_b_*.txt | paste -sd+ | bc)"
echo "Refused (event full):     $(grep -h -c 'is full' out_b_*.txt | paste -sd+ | bc)"

echo; echo "##### Server NOTICE broadcast (event 102 became full in TEST 5)"
echo "Clients that were logged in at that moment and saw the notice: $(grep -l 'now full' out_a_*.txt | wc -l)"

echo; echo "##### TEST 8: client killed without saying goodbye (kill -9)"
( echo S1011; sleep 30 ) | ./client 127.0.0.1 $PORT > /dev/null &
CLIENT_PID=$!
sleep 1
kill -9 $CLIENT_PID
sleep 1
echo "(client $CLIENT_PID killed; see the server log below)"

echo; echo "##### TEST 9: raw connection sends LIST without logging in"
exec 3<>/dev/tcp/127.0.0.1/$PORT
read -r reply <&3; echo "server: $reply"
echo "LIST" >&3
read -r reply <&3; echo "server: $reply"
exec 3>&-
sleep 1

echo; echo "##### TEST 10: a client is still connected when the server stops"
( echo S1012; sleep 20 ) | ./client 127.0.0.1 $PORT > out_c.txt &
sleep 1

echo; echo "##### Persistent storage file (registrations.txt)"
echo "Event 101: $(grep -c '^101 ' registrations.txt)  Event 102: $(grep -c '^102 ' registrations.txt)  Event 103: $(grep -c '^103 ' registrations.txt)"

echo; echo "##### Graceful server shutdown (SIGINT)"
kill -INT $SERVER_PID
wait $SERVER_PID 2>/dev/null
sleep 1
echo "--- what the connected client printed ---"
tail -n 4 out_c.txt

echo; echo "################ SERVER LOG ################"
cat server.log
