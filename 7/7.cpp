/*
 PRACTICAL 7: SELECTIVE REPEAT ARQ AND WIRESHARK
 ------------------------------------------------
 Selective Repeat sends multiple frames without waiting for each ACK.
 The receiver stores out-of-order frames and acknowledges each separately.
 The sender retransmits only unacknowledged frames whose timers expire.
 This program uses UDP on one Windows PC (loopback address 127.0.0.1).
 Original executable logic is preserved; comments are for viva preparation.
*/

#include <iostream>   // cout, endl: display output on the console.
#include <string>     // string, substr(), to_string(): text operations.
#include <vector>     // vector: dynamically sized array.
#include <chrono>     // Clock and duration types for measuring time.
#include <cstdlib>    // atoi(): convert command-line text to an integer.
#include <winsock2.h> // Windows sockets: SOCKET, send(), recv(), bind(), etc.
#include <ws2tcpip.h> // Additional TCP/IP networking declarations.
using namespace std;  // Use standard names without the std:: prefix.

const int WINDOW = 4;     // Maximum number of frames in each sliding window.
const int MOD = 8;        // Sequence numbers are 0 through 7, then repeat.
const int PORT = 5004;    // Fixed UDP port of the receiver.
const int TIMEOUT = 2000; // Individual frame timeout in milliseconds (2 s).

// const means the value cannot be changed after initialization.
// With 8 sequence numbers (3 bits), Selective Repeat permits a window <= 4.
// This keeps the current and previous windows separate in sequence space.
using Clock = chrono::steady_clock; // Type alias: shorter name for a clock.
// steady_clock is monotonic: it is suitable for elapsed-time measurement
// because changing the system wall clock does not reset its progression.

// ================================================================
// 1. RECEIVER FUNCTION
// ================================================================
// void: this function returns no value.
// SOCKET sock: handle identifying the UDP socket created in main().
// sockaddr_in address: IPv4 address structure containing IP and port.
// Both parameters are passed by value (copies of the handle/structure).
void receiver(SOCKET sock, sockaddr_in address) {

    // bind() assigns a local IP address and port to the socket.
    // sock: socket to bind; (sockaddr*)&address: pointer to address,
    // cast to the generic address type required by Winsock;
    // sizeof(address): size of that structure in bytes.
    // & obtains an address; * in a type denotes a pointer.
    // SOCKET_ERROR is the Winsock failure return value (-1).
    if (bind(sock, (sockaddr*)&address,
             sizeof(address)) == SOCKET_ERROR) {

        cout << "Bind failed\n"; // Display error; \n starts a new line.
        return;                  // Exit receiver(), not the entire program.
    }

    int base = 0; // Sequence number of the next frame to deliver in order.

    bool received[MOD] = {}; // 8 flags, all false initially: frame buffered?
    char stored[MOD] = {};   // 8 character slots, initially zero-filled.
    // Example: received[3] = true means frame 3 is waiting in stored[3].
    // [] selects an array element. Array indices start at zero.

    string receivedData; // Empty string holding all in-order delivered data.

    cout << "Receiver waiting...\n";

    while (true) { // Infinite loop: wait for packets until stopped or error.

        char buffer[100]; // Temporary array for up to 100 received bytes.

        sockaddr_in sender = {}; // Will hold the actual sender IP and port.
        int len = sizeof(sender); // Input capacity of the address structure.

        // recvfrom() receives one UDP datagram and its source address.
        // sock: receiving socket; buffer: destination for bytes;
        // sizeof(buffer): maximum bytes; 0: no special flags;
        // (sockaddr*)&sender: output pointer for source address;
        // &len: pointer to address length (updated by recvfrom()).
        // n is the number of bytes received, or SOCKET_ERROR on failure.
        int n = recvfrom(sock, buffer, sizeof(buffer),
                         0, (sockaddr*)&sender, &len);

        if (n == SOCKET_ERROR) {
            cout << "Receiving failed\n";
            break; // Exit the receiver loop; main() will clean up.
        }

        string frame(buffer, n); // Construct string using exactly n bytes.
        // No terminating '\0' is required for this string constructor.

        // Expected packet: "DATA 3 D" (exactly 8 characters).
        // Index:           01234567
        // Prefix at 0..4, sequence at 5, space at 6, payload at 7.
        // size() returns number of characters; substr(start, count)
        // returns part of a string; || means OR; != means not equal.
        // Short-circuit OR prevents indexing a frame of incorrect size.
        if (frame.size() != 8 ||
            frame.substr(0, 5) != "DATA " ||
            frame[5] < '0' || frame[5] > '7' ||
            frame[6] != ' ')

            continue; // Ignore malformed packet; begin next loop iteration.

        int seq = frame[5] - '0'; // Convert character '3' to integer 3.
        char data = frame[7];     // Extract the one-character payload.

        cout << "\nReceived Frame " << seq
             << ": " << data << endl; // endl: newline and flush output.

        // Forward circular distance from receiver base to received seq.
        // % gives remainder; adding MOD avoids a negative result here.
        // Example: base=6, seq=0 -> (0-6+8)%8 = 2 (inside window).
        int distance = (seq - base + MOD) % MOD;

        // && means AND; ! means logical NOT.
        // Accept only a frame inside current window that is not buffered.
        if (distance < WINDOW && !received[seq]) {

            received[seq] = true; // Mark this sequence slot as occupied.
            stored[seq] = data;   // Store its payload, even if out of order.

            if (seq != base)
                cout << "Out-of-order frame buffered\n";

            // Deliver consecutive buffered frames starting at base.
            // If the base frame is missing, the loop cannot run yet.
            while (received[base]) {

                receivedData += stored[base]; // Append char to output string.
                received[base] = false;       // Free the slot after delivery.

                base = (base + 1) % MOD; // Slide window, wrapping 7 -> 0.
            }

            cout << "Received Data: "
                 << receivedData << endl;
        }
        else {
            // Already buffered or outside the current receiver window.
            cout << "Duplicate frame discarded\n";
        }

        // Individual ACK: ACK 3 confirms frame 3 only, not frames 0..3.
        // to_string(seq) converts integer 3 into the string "3".
        string ack = "ACK " + to_string(seq);

        // sendto() sends one UDP datagram to an explicitly given destination.
        // sock: socket; ack.c_str(): pointer to bytes of ACK string;
        // ack.size(): bytes to send (not including terminating null);
        // 0: no special flags; (sockaddr*)&sender: destination address;
        // len: destination address structure length returned by recvfrom().
        // Duplicate frames are acknowledged again in case earlier ACK was lost.
        if (sendto(sock, ack.c_str(), ack.size(), 0,
                   (sockaddr*)&sender, len) == SOCKET_ERROR) {

            cout << "ACK sending failed\n";
            continue; // Keep receiver running even if this ACK fails.
        }

        cout << "Sent: " << ack << endl;
    }
}

// ================================================================
// 2. SENDER FUNCTION
// ================================================================
// sock: UDP socket already associated with the receiver via connect().
// data: entire message, e.g. "ABCDEFGH"; each character is one frame.
// lostFrame: zero-based absolute index to skip once (-1 means no loss).
// Example call: sender(sock, data, 2); loses C in ABCDEFGH once.
void sender(SOCKET sock, string data, int lostFrame) {

    int total = data.size(); // Total number of characters/frames.
    int base = 0;            // Absolute index of oldest unacknowledged frame.
    // Sender base is an absolute index, unlike receiver base (0..7).

    vector<bool> acknowledged(total, false); // One false ACK flag per frame.
    vector<int> attempts(total, 0);          // One zero attempt count per frame.
    // vector<T>(count, initialValue): create count elements of type T.
    // A vector can have a size determined at runtime, unlike fixed arrays.

    vector<Clock::time_point> timer(total); // One timestamp per frame.
    // Clock::time_point is a type representing an instant on this clock.
    // :: is the scope resolution operator, selecting a name inside a scope.
    // Timestamps are assigned before use; attempts[i] guards the first send.

    cout << "Window Size: " << WINDOW << endl;

    while (base < total) { // Continue until every frame is acknowledged.

        // Examine only current window: base through base+WINDOW-1.
        // Also check i < total to avoid accessing beyond the last character.
        // for(initialization; condition; update); i++ increments i by one.
        for (int i = base;
             i < base + WINDOW && i < total; i++) {

            if (acknowledged[i])
                continue; // Already ACKed: never retransmit this frame here.

            // A frame that has previously been attempted has its own timer.
            if (attempts[i] > 0) {

                // now() returns current time; subtracting timestamps gives
                // elapsed duration. milliseconds(TIMEOUT) means 2000 ms.
                // If less than 2 seconds elapsed, leave this frame alone.
                if (Clock::now() - timer[i] <
                    chrono::milliseconds(TIMEOUT))

                    continue;
            }

            if (attempts[i] >= 3) { // Max 3 attempts including initial send.
                cout << "Retry limit reached\n";
                return; // Abort this transmission after retry limit.
            }

            attempts[i]++;          // Count this send attempt (or simulated loss).
            timer[i] = Clock::now(); // Start/restart this particular frame timer.

            int seq = i % MOD; // Convert absolute index to sequence 0..7.
            // Examples: i=7 -> 7, i=8 -> 0, i=9 -> 1.

            // Simulate a lost frame by not sending it on its first attempt.
            if (i == lostFrame && attempts[i] == 1) {

                cout << "Frame " << seq
                     << " intentionally lost\n";

                continue; // Other frames in this window may still be sent.
            }

            if (attempts[i] == 1)
                cout << "Sending Frame "; // First attempt.
            else
                cout << "Retransmitting Frame "; // Later attempt.

            cout << seq << ": " << data[i] << endl;

            // Build the wire format, e.g. "DATA 2 C".
            // + concatenates strings and the final single character.
            string frame = "DATA " + to_string(seq)
                           + " " + data[i];

            // send() uses the destination already configured by connect().
            // sock: UDP socket; frame.c_str(): pointer to packet bytes;
            // frame.size(): byte count; 0: no special flags.
            if (send(sock, frame.c_str(),
                     frame.size(), 0) == SOCKET_ERROR) {

                cout << "Sending failed\n";
                return;
            }
        }

        // Poll for one individual ACK after scanning the current window.
        char buffer[100]; // Temporary storage for acknowledgment bytes.

        // recv(sock, buffer, maxBytes, flags) returns bytes read or error.
        // The socket receive timeout is 100 ms (set in main), NOT 2000 ms.
        // Frequent polling allows checking each frame's timer repeatedly.
        int n = recv(sock, buffer, sizeof(buffer), 0);

        if (n == SOCKET_ERROR) {

            // WSAGetLastError() gives the Winsock error code for last failure.
            // WSAETIMEDOUT means no ACK arrived within the receive wait.
            if (WSAGetLastError() == WSAETIMEDOUT)
                continue; // Recheck timers; do not immediately resend all frames.

            cout << "Receiving failed\n"; // Any other receive error is fatal.
            return;
        }

        string ack(buffer, n); // Convert exactly n received bytes to a string.

        // Valid ACK format: "ACK 3" (5 characters).
        // Reject incorrect length, prefix, or sequence number.
        if (ack.size() != 5 ||
            ack.substr(0, 4) != "ACK " ||
            ack[4] < '0' || ack[4] > '7')

            continue;

        int seq = ack[4] - '0'; // Convert digit character into integer.

        cout << "Received: " << ack << endl;

        // Locate corresponding absolute frame within the current window.
        // Since WINDOW < MOD, sequence numbers within a window are unique.
        for (int i = base;
             i < base + WINDOW && i < total; i++) {

            // Match sequence number and ensure a send attempt was made.
            if (i % MOD == seq && attempts[i] > 0) {

                acknowledged[i] = true; // Mark only this frame acknowledged.
                break; // Stop searching once its matching index is found.
            }
        }

        // Slide only past consecutive acknowledged frames at the base.
        // Example: ACK 3 arrives, but ACK 2 missing -> base remains at 2.
        // When ACK 2 arrives, base may advance past both 2 and 3.
        // Short-circuit && avoids accessing acknowledged[total].
        while (base < total && acknowledged[base]) {

            base++; // Advance absolute sender index by one.
        }
    }

    cout << "\nAll frames transmitted successfully\n";
}

// ================================================================
// 3. MAIN FUNCTION: PROGRAM ENTRY POINT
// ================================================================
// int: returns an exit status to the operating system (0 = normal exit).
// argc: argument count including executable name.
// argv: array of pointers to command-line strings (char*).
// Example: .\7.exe send ABCDEFGH 2
// argc=4; argv[0]=executable; argv[1]="send";
// argv[2]="ABCDEFGH"; argv[3]="2".
int main(int argc, char* argv[]) {

    if (argc < 2) { // At least a mode argument is required.
        cout << "sr.exe recv\n";
        cout << "sr.exe send ABCDEFGH 2\n";
        return 1; // Exit with nonzero status: invalid usage.
    }

    string mode = argv[1]; // Copy mode text into C++ string for comparison.

    WSADATA wsa; // Structure filled with Windows socket library information.

    // WSAStartup(version, outputPointer) initializes the Winsock library.
    // MAKEWORD(2, 2) builds the requested Winsock version 2.2 value.
    // &wsa passes the address of the structure to receive startup data.
    // WSAStartup returns 0 on success, nonzero on failure.
    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) {
        cout << "Winsock initialization failed\n";
        return 1;
    }

    // socket(addressFamily, socketType, protocol): create a socket handle.
    // AF_INET = IPv4; SOCK_DGRAM = datagram socket (UDP here);
    // 0 = choose default protocol for the given family/type (UDP).
    SOCKET sock = socket(AF_INET, SOCK_DGRAM, 0);

    if (sock == INVALID_SOCKET) { // Special value indicating creation failure.
        cout << "Socket creation failed\n";
        WSACleanup(); // Release Winsock initialization before exiting.
        return 1;
    }

    sockaddr_in address = {}; // Zero-initialize the IPv4 address structure.

    address.sin_family = AF_INET; // Address uses IPv4.
    address.sin_port = htons(PORT); // Host TO Network Short: convert port byte order.
    address.sin_addr.s_addr = inet_addr("127.0.0.1"); // Loopback IPv4 in network order.
    // Dot operator selects a structure member; 127.0.0.1 means this same PC.

    if (mode == "recv") { // Receiver mode selected by command line.

        receiver(sock, address); // Arguments: socket handle and local address.
    }

    else if (mode == "send" && argc >= 3) { // Sender requires message argument.

        string data = argv[2]; // Message to send, e.g. ABCDEFGH.
        int lostFrame = -1;    // Default: do not simulate loss.

        if (argc >= 4)
            lostFrame = atoi(argv[3]); // Convert text "2" to integer 2.
        // atoi does not strictly validate numeric input (e.g. "abc" -> 0).

        DWORD wait = 100; // Windows unsigned 32-bit type; receive wait in ms.

        // Reject empty message, loss index below -1, or index outside data.
        // empty() tests if string has zero characters.
        // (int) casts unsigned size() result to int for comparison.
        if (data.empty() || lostFrame < -1 ||
            lostFrame >= (int)data.size()) {

            cout << "Invalid data or lost frame\n";
        }

        // connect(sock, addressPointer, addressLength) sets default UDP peer.
        // Unlike TCP, UDP connect() performs no connection handshake and
        // does not guarantee that a receiver is present or data is delivered.
        else if (connect(sock, (sockaddr*)&address,
                         sizeof(address)) == SOCKET_ERROR) {

            cout << "Connection setup failed\n";
        }

        // setsockopt(sock, level, option, valuePointer, valueLength).
        // SOL_SOCKET: socket-level option; SO_RCVTIMEO: receive timeout.
        // (char*)&wait: pointer to the timeout value in required byte form;
        // sizeof(wait): size of that DWORD in bytes.
        // After 100 ms without data, recv() returns a timeout error.
        // This short wait is independent of each frame's 2000 ms timer.
        else if (setsockopt(sock, SOL_SOCKET, SO_RCVTIMEO,
                           (char*)&wait, sizeof(wait))
                           == SOCKET_ERROR) {

            cout << "Timeout setup failed\n";
        }
        else {

            sender(sock, data, lostFrame); // Start Selective Repeat sender.
        }
    }
    else {

        cout << "Invalid command\n"; // Unknown mode or missing message.
    }

    closesocket(sock); // Close socket handle and release socket resources.
    WSACleanup();      // Balance successful WSAStartup() call.

    return 0; // End main normally (original code uses 0 even for some errors).
}

/*
==================================================================
 QUICK DRY RUN: ABCDEFGH, lostFrame = 2
==================================================================
 Index:      0 1 2 3 4 5 6 7
 Character:  A B C D E F G H

 1. Sender initially sends 0:A, 1:B, skips 2:C, and sends 3:D.
 2. Receiver delivers A and B, then stores D without delivering it.
    Receiver base is 2. received[3] is true; stored[3] contains D.
 3. Receiver sends ACK 0, ACK 1, ACK 3 individually.
 4. Sender processes ACK 0 and ACK 1, moving base to 2. This allows
    frames 4:E and 5:F to be sent, even though frame 2 is still missing.
 5. Receiver buffers E and F if they arrive before C and ACKs them.
 6. ACK 3, ACK 4 and ACK 5 mark their own frames. Base remains 2.
 7. After frame 2's 2000 ms timer expires, sender retransmits C.
    Previously acknowledged frames are not retransmitted.
 8. Receiver delivers C, followed by buffered D, E, F in order.
    Receiver base advances to 6 and it sends ACK 2.
 9. On ACK 2, sender can slide past acknowledged 2,3,4,5 to base 6.
 10. Sender sends G and H. Receiver delivers and ACKs them.
 11. Sender base reaches 8 (total); final received data is ABCDEFGH.

 This describes the expected normal loopback demonstration. Actual packet
 timing and print ordering may vary. If an ACK is also lost, its frame
 may be retransmitted even when its payload already reached the receiver.

==================================================================
 VIVA QUESTIONS AND SHORT ANSWERS
==================================================================
 Q1. What is ARQ? Automatic Repeat Request: reliable delivery using
     acknowledgments and retransmissions.
 Q2. What is Selective Repeat? A sliding-window protocol that buffers
     out-of-order frames and retransmits only unacknowledged timed-out frames.
 Q3. Difference from Go-Back-N? GBN discards out-of-order frames and uses
     cumulative ACKs; SR buffers them and uses individual ACKs.
 Q4. Why MOD=8? Eight sequence values represent a 3-bit sequence number.
 Q5. Why WINDOW=4? SR requires window size <= half sequence number space
     to separate adjacent windows (4 <= 8/2).
 Q6. Why modulo? To reuse sequence numbers after reaching 7.
 Q7. What is base? Oldest unacknowledged absolute index at sender; next
     in-order sequence to deliver at receiver.
 Q8. Why received[] and stored[]? Track buffered frames and their payload.
 Q9. Why vector<bool> acknowledged? Track ACK status of every message frame.
 Q10. Why vector<int> attempts? Limit each frame to three attempts.
 Q11. Why separate timers? Each frame may be sent/ACKed at different times.
 Q12. Why steady_clock? It measures elapsed time monotonically.
 Q13. Difference between wait and TIMEOUT? wait=100 ms is socket polling;
      TIMEOUT=2000 ms is the retransmission threshold for each frame.
 Q14. What happens on ACK 3? Only frame 3 is marked acknowledged.
 Q15. What if ACK 2 is missing? The sender window cannot slide past 2.
 Q16. Why send duplicate ACKs? The original ACK might have been lost.
 Q17. Why UDP? It allows demonstrating reliability in application code
      instead of relying on TCP's built-in reliable transport.
 Q18. What does connect() do in UDP? Sets the default peer, without handshake.
 Q19. Why recvfrom() on receiver? It obtains the sender's address for ACKs.
 Q20. What is the loopback IP and port? 127.0.0.1 and UDP 5004.
 Q21. Is SR more efficient than GBN? Often under packet loss, because it
      avoids unnecessary retransmissions, but needs more storage and timers.
 Q22. Does this program implement CRC? No; it validates frame format and
      demonstrates loss recovery, not application-level bit-error detection.

 LIMITATIONS OF THIS CLASSROOM IMPLEMENTATION (logic unchanged):
 - Receiver must restart between sender runs; no session setup/end marker.
 - Receiver ACKs all well-formed packets, including outside-window ones.
   For this equal half-space window these are classified as duplicates;
   arbitrarily delayed packets across sequence-number reuse can be ambiguous.
 - A simulated lost send counts as one attempt. ACK validation has no
   session identifier. Numeric input uses atoi without strict validation.
 - This is a single-peer loopback demonstration, not a production protocol.

==================================================================
 PRACTICAL EXECUTION AND WIRESHARK
==================================================================
 1. Open PowerShell: cd D:\cn_exam_practical\7_th
 2. Compile: g++ -std=c++14 7.cpp -o 7.exe -lws2_32
    -std=c++14 selects C++14; -o names output; -lws2_32 links Winsock.
 3. Open Wireshark, select Adapter for loopback traffic capture, start
    capture and apply display filter: udp.port == 5004
 4. Test 1: Terminal 1: .\7.exe recv
            Terminal 2: .\7.exe send ABCDEFGH -1
 5. Restart receiver (Ctrl+C, then .\7.exe recv).
    Test 2: Terminal 2: .\7.exe send ABCDEFGH 2
 6. Restart receiver again for optional wraparound test:
    Terminal 2: .\7.exe send ABCDEFGHIJKL 3
 7. Observe individual ACKs, buffering, timeout and selective retransmission.
    The intentionally skipped initial frame is absent from the capture.
 8. Expand UDP and Data in Wireshark and inspect the DATA and ACK strings.
 9. Stop capture and save as sr_capture.pcapng. Stop receiver with Ctrl+C.
 Result expected: Selective Repeat ARQ demonstrated over UDP on one PC.

==================================================================
 ALGORITHMS (FOR PRACTICAL JOURNAL AND VIVA)
==================================================================
 A. MAIN ALGORITHM
 1. Start. Read command-line arguments and select sender/receiver mode.
 2. Initialize Winsock 2.2 and create an IPv4 UDP socket.
 3. Set address to 127.0.0.1 and port 5004.
 4. If receiver mode, call receiver().
 5. If sender mode, read data and optional lost-frame index; validate them.
 6. Set default UDP peer and receive timeout of 100 ms; call sender().
 7. Close socket, clean up Winsock and stop.

 B. SENDER ALGORITHM
 1. Set base=0 and total=message length.
 2. Initialize ACK flags=false and attempt counters=0 for all frames.
 3. Repeat while base < total:
    a. Scan frames from base to min(base+WINDOW,total)-1.
    b. Skip acknowledged frames and previously attempted frames whose
       individual timers have not expired.
    c. If an eligible frame already has three attempts, report failure.
    d. Increment attempt counter and set timer to current time.
    e. Compute sequence = index modulo MOD.
    f. Skip the selected lost frame on its first attempt; otherwise send it.
    g. Receive one ACK with a short 100 ms wait.
    h. On receive timeout, return to the window scan; on other error, abort.
    i. Validate ACK; find matching attempted frame in the window and mark it.
    j. Advance base while consecutive frames at base are acknowledged.
 4. Print success and return when all frames are acknowledged.

 C. RECEIVER ALGORITHM
 1. Bind UDP socket to 127.0.0.1:5004.
 2. Set base=0, initialize received flags and storage, empty output string.
 3. Repeatedly receive a UDP datagram and sender address.
 4. Validate DATA format and extract sequence number and payload.
 5. Calculate distance = (seq-base+MOD) modulo MOD.
 6. If inside window and not already buffered, mark and store frame.
 7. While the base frame is buffered, deliver its data, clear its flag,
    and advance base = (base+1) modulo MOD.
 8. Otherwise discard duplicate/outside-window data.
 9. Send individual ACK containing the received sequence number.
 10. Repeat until stopped or receiving fails.
==================================================================
*/
