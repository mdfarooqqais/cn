/*
 PRACTICAL 5 - ONE BIT ARQ (ALTERNATING BIT PROTOCOL)
 Aim: Demonstrate reliable transmission over UDP using acknowledgments,
 timeouts, retransmission and duplicate detection.
 Each character is sent in a separate frame. Only one frame is outstanding.
 Sequence numbers alternate between 0 and 1.
*/

#include <iostream>  // cout: display output; endl: newline and flush
#include <string>    // string, substr(), size(), to_string()
#include <winsock2.h> // Windows sockets: socket, bind, send, recv, etc.
#include <ws2tcpip.h> // Additional Windows networking declarations
using namespace std; // Use string and cout without the std:: prefix

const int PORT = 5002; // const: value cannot be changed; UDP receiver port

// ======================= RECEIVER =======================
// void: this function does not return a value.
// SOCKET sock: handle identifying the UDP socket created in main().
// sockaddr_in address: IPv4 address structure containing IP and port.
// bool loss: true enables simulated ACK loss; false means normal operation.
void receiver(SOCKET sock, sockaddr_in address, bool loss) {

    // bind associates the socket with the local IP address and port.
    // Arguments: socket, pointer to address, size of address structure.
    // &address obtains its memory address; (sockaddr*) casts the pointer
    // to the generic address type required by Winsock.
    // sizeof gives the size in bytes. SOCKET_ERROR means failure.
    if (bind(sock, (sockaddr*)&address,
             sizeof(address)) == SOCKET_ERROR) {

        cout << "Bind failed\n"; // << inserts text into output; \n is newline
        return; // Leave this void function immediately
    }

    int expected = 0; // First valid frame must have sequence number 0
    string receivedData; // Initially empty; stores accepted characters

    cout << "Receiver waiting...\n";

    while (true) { // Infinite loop: keep receiving until stopped or error

        char buffer[100]; // Temporary array for up to 100 incoming bytes

        sockaddr_in sender = {}; // Zero-initialize structure for sender IP/port
        int len = sizeof(sender); // Initially the capacity of that structure

        // recvfrom receives one UDP datagram and records its source address.
        // sock: receiving socket; buffer: destination for received bytes;
        // sizeof(buffer): maximum bytes; 0: no special flags;
        // (sockaddr*)&sender: output address of remote sender;
        // &len: pointer to length, which Winsock may update.
        // Returns number of bytes received, or SOCKET_ERROR on failure.
        int n = recvfrom(sock, buffer, sizeof(buffer),
                         0, (sockaddr*)&sender, &len);

        if (n == SOCKET_ERROR) { // == compares two values
            cout << "Receiving failed\n";
            break; // Exit the nearest loop
        }

        string frame(buffer, n); // Construct string from exactly n bytes;
                                 // no null terminator is required.

        // A valid frame looks like "DATA 0 A" (8 characters).
        // Index:  0 1 2 3 4 5 6 7
        // Value:  D A T A   0   A
        // size(): number of characters. substr(0,5): first five characters.
        // [] accesses a character by zero-based index.
        // != means not equal; || means OR; && means AND.
        // Short-circuit OR avoids indexing a frame of incorrect length.
        if (frame.size() != 8 ||
            frame.substr(0, 5) != "DATA " ||
            (frame[5] != '0' && frame[5] != '1') ||
            frame[6] != ' ')
            continue; // Ignore invalid frame and start next loop iteration

        int seq = frame[5] - '0'; // Convert character '0'/'1' to integer 0/1
        char data = frame[7]; // Extract the actual payload character

        cout << "\nReceived Frame " << seq
             << ": " << data << endl;

        // Accept only the sequence number currently expected.
        if (seq == expected) {

            receivedData += data; // Append character to accumulated message

            cout << "Received Data: "
                 << receivedData << endl;

            expected = 1 - expected; // Toggle: 0 becomes 1, 1 becomes 0

            // Simulate losing the ACK for the first accepted frame 1.
            // Data is already accepted and expected is already toggled.
            if (loss && seq == 1) {

                cout << "ACK intentionally lost\n";

                loss = false; // Disable simulation so ACK is lost only once
                continue; // Skip sendto below; sender will time out
            }
        }
        else {
            // Retransmitted frame has already been accepted.
            // Do not append its data again, but still acknowledge it.
            cout << "Duplicate frame discarded\n";
        }

        // to_string converts an integer into a string: 1 becomes "1".
        // + joins strings, producing "ACK 0" or "ACK 1".
        string ack = "ACK " + to_string(seq);

        // sendto sends a UDP datagram to a specified destination.
        // sock: socket; ack.c_str(): pointer to message bytes;
        // ack.size(): number of bytes (excluding terminating null);
        // 0: default flags; (sockaddr*)&sender: destination IP and port;
        // len: size of destination address structure.
        if (sendto(sock, ack.c_str(), ack.size(), 0,
                   (sockaddr*)&sender, len) == SOCKET_ERROR) {

            cout << "ACK sending failed\n";
        }
        else {
            cout << "Sent: " << ack << endl;
        }
    }
}

// ======================== SENDER ========================
// sock: UDP socket with its default remote peer configured by connect().
// data: message to transmit, e.g. "ABCD"; passed by value (a copy).
void sender(SOCKET sock, string data) {

    int seq = 0; // Start with sequence number 0

    // Range-based for loop: ch takes each character of data in order.
    for (char ch : data) {

        // Build frame once for this character; retries use the same frame.
        // Example: seq=0, ch='A' -> "DATA 0 A".
        string frame = "DATA " + to_string(seq)
                       + " " + ch;

        bool acknowledged = false; // True only after matching ACK arrives

        // Start at attempt 1; repeat while <= 3; attempt++ adds one.
        // Three total attempts = one original send + at most two retries.
        for (int attempt = 1; attempt <= 3; attempt++) {

            cout << "\nSending Frame "
                 << seq << ": " << ch << endl;

            // send sends data to the default peer of the connected UDP socket.
            // Arguments: socket, pointer to bytes, byte count, flags (0).
            // c_str() gives a pointer to the string's character storage.
            if (send(sock, frame.c_str(),
                     frame.size(), 0) == SOCKET_ERROR) {

                cout << "Sending failed\n";
                return; // Stop sender function on socket failure
            }

            char buffer[100]; // Temporary memory for incoming ACK

            // recv receives a datagram from the configured peer.
            // Arguments: socket, receiving buffer, capacity, flags (0).
            // Blocks until data arrives, an error occurs, or timeout expires.
            int n = recv(sock, buffer, sizeof(buffer), 0);

            if (n == SOCKET_ERROR) {

                // WSAGetLastError retrieves the latest Winsock error code.
                // WSAETIMEDOUT means the receive timeout expired.
                if (WSAGetLastError() != WSAETIMEDOUT) {
                    cout << "Receiving failed\n";
                    return; // Other socket errors terminate transmission
                }

                cout << "ACK timeout\n"; // No ACK received within 2 seconds
            }
            else {

                string ack(buffer, n); // Convert received bytes to string

                // Only accept an ACK matching the outstanding sequence number.
                if (ack == "ACK " + to_string(seq)) {

                    cout << "Received: " << ack << endl;

                    acknowledged = true; // Mark this frame successful
                    break; // Leave retry loop, not the outer character loop
                }

                cout << "Invalid ACK\n";
            }

            if (attempt < 3) // Retry only when another attempt is available
                cout << "Retransmitting frame...\n";
        }

        // ! means NOT: true here if no matching ACK was received.
        if (!acknowledged) {
            cout << "Transmission failed\n";
            return; // Do not advance to next character after failure
        }

        // Advance sequence number only after successful acknowledgment.
        seq = 1 - seq; // 0 -> 1 -> 0 -> 1 ...
    }

    cout << "\nAll frames transmitted successfully\n";
}

// ========================= MAIN =========================
// int: returns an exit status to the operating system.
// argc: argument count, including executable name.
// argv: array of pointers to command-line argument strings.
// Example: .\5.exe send ABCD -> argc=3, argv[0]=executable,
// argv[1]="send", argv[2]="ABCD".
int main(int argc, char* argv[]) {

    if (argc < 2) { // Need at least the executable name and operating mode
        cout << "arq.exe recv\n";
        cout << "arq.exe recv loss\n";
        cout << "arq.exe send ABCD\n";
        return 1; // Nonzero exit status indicates failure
    }

    string mode = argv[1]; // Convert command-line C string to C++ string

    // WSADATA is a structure holding Winsock initialization information.
    WSADATA wsa;

    // WSAStartup initializes Windows networking before using sockets.
    // MAKEWORD(2,2) requests Winsock version 2.2; &wsa is output pointer.
    // Return value 0 means initialization succeeded.
    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) {
        cout << "Winsock initialization failed\n";
        return 1;
    }

    // socket creates a communication endpoint and returns its handle.
    // AF_INET: IPv4; SOCK_DGRAM: datagram socket (UDP);
    // 0: select the default protocol for this address/socket type (UDP).
    SOCKET sock = socket(AF_INET, SOCK_DGRAM, 0);

    if (sock == INVALID_SOCKET) { // Socket creation failed
        cout << "Socket creation failed\n";
        WSACleanup(); // Release Winsock resources initialized earlier
        return 1;
    }

    sockaddr_in address = {}; // Initialize all address fields to zero

    address.sin_family = AF_INET; // IPv4 address family; dot accesses member
    address.sin_port = htons(PORT); // Host TO Network Short: convert port
                                    // to network byte order (big-endian)
    address.sin_addr.s_addr = inet_addr("127.0.0.1"); // Convert IPv4 text to
                                    // network-order address; loopback = same PC

    if (mode == "recv") {

        bool loss = false; // Default: no intentionally lost acknowledgment

        // Short-circuit AND: argv[2] is read only when it exists.
        if (argc >= 3 && string(argv[2]) == "loss")
            loss = true;

        // Arguments are actual values passed to receiver's parameters.
        receiver(sock, address, loss);
    }

    // Sender requires a message as the third command-line argument.
    else if (mode == "send" && argc >= 3) {

        DWORD timeout = 2000; // Windows unsigned 32-bit type; milliseconds

        // UDP connect sets a default remote IP/port; it does NOT create
        // a TCP connection or perform a handshake. send()/recv() can then
        // use that peer without specifying its address every time.
        // Arguments: socket, pointer to remote address, address size.
        if (connect(sock, (sockaddr*)&address,
                    sizeof(address)) == SOCKET_ERROR) {

            cout << "Connection setup failed\n";
        }
        // setsockopt changes a socket option.
        // sock: socket handle; SOL_SOCKET: socket-level option;
        // SO_RCVTIMEO: receive timeout; (char*)&timeout: pointer to value;
        // sizeof(timeout): size in bytes of the option value.
        else if (setsockopt(sock, SOL_SOCKET, SO_RCVTIMEO,
                           (char*)&timeout, sizeof(timeout))
                           == SOCKET_ERROR) {

            cout << "Timeout setup failed\n";
        }
        else {

            sender(sock, argv[2]); // argv[2] implicitly converts to string
        }
    }
    else {
        cout << "Invalid command\n";
    }

    closesocket(sock); // Close socket and release its resources
    WSACleanup(); // End this program's use of Winsock

    return 0; // Normal exit status (program's original behavior)
}

/*
================ PRACTICAL EXECUTION ================
1. Open PowerShell: cd D:\cn_exam_practical\5_th
2. Compile: g++ -std=c++14 5.cpp -o 5.exe -lws2_32
   -std=c++14 selects C++14; -o names output; -lws2_32 links Winsock.
3. Wireshark: select Adapter for loopback traffic capture, start capture.
   Display filter: udp.port == 5002
4. Normal test:
   Terminal 1: .\5.exe recv
   Terminal 2: .\5.exe send ABCD
5. Stop receiver with Ctrl+C, then restart it for loss test:
   Terminal 1: .\5.exe recv loss
   Terminal 2: .\5.exe send ABCD
6. Inspect UDP payloads DATA 0 A, DATA 1 B, ACK 0, ACK 1, etc.
7. Stop capture, save arq_capture.pcapng and stop receiver with Ctrl+C.

================ DRY RUN: ABCD WITH ACK LOSS ================
Step   Frame       Receiver action             Response
1      DATA 0 A    Accept A; expected=1        ACK 0
2      DATA 1 B    Accept B; expected=0        ACK suppressed
3      DATA 1 B    Duplicate; keep AB          ACK 1
4      DATA 0 C    Accept C; expected=1        ACK 0
5      DATA 1 D    Accept D; expected=0        ACK 1
Between steps 2 and 3, the sender waits 2000 ms and retransmits B.
Final received message: ABCD (not ABBCD).

================ QUICK VIVA QUESTIONS ================
1. What is ARQ? Automatic Repeat reQuest: retransmit when required.
2. Why One Bit? One sequence bit represents two values, 0 and 1.
3. What is Stop-and-Wait? Send one frame, wait for ACK, then send next.
4. What is ACK? Acknowledgment of receipt of a particular frame.
5. Why toggle sequence numbers? Distinguish a new frame from a retry.
6. What if ACK is lost? Sender times out and retransmits the same frame.
7. Why acknowledge duplicates? Sender may not have received the first ACK.
8. Why UDP? It does not provide built-in reliable delivery; ARQ is
   implemented by our application for demonstration.
9. Does UDP connect establish a session? No; it sets the default peer.
10. What is a timeout? Maximum wait for a receive operation (2 seconds).
11. Why restart receiver for every new sender test? Both must start with
    sequence number 0 and receiver should start with empty receivedData.
12. Does this code detect corrupted payloads using CRC? No. It validates
    frame format but does not implement a separate application checksum.
13. Does this guarantee delivery forever? No. It stops after three attempts.
14. Does loss mode drop the data? No. It suppresses one ACK after accepting B
    in the ABCD example (first accepted sequence-1 frame in general).
15. Parameter vs argument? In receiver(..., bool loss), loss is a parameter.
    In receiver(sock, address, loss), the supplied values are arguments.
16. Why &len in recvfrom? Winsock needs to update the address length.
17. Why no NACK? This implementation uses ACKs and timeouts for retries.
18. What is loopback? 127.0.0.1 sends traffic within the same computer.

================ ALGORITHM ================
A. MAIN ALGORITHM
1. Start and read command-line arguments.
2. Initialize Winsock and create an IPv4 UDP socket.
3. Set IP to 127.0.0.1 and port to 5002.
4. If mode is recv, read optional loss flag and call receiver.
5. Otherwise if mode is send, configure default remote peer, set receive
   timeout to 2000 ms, and call sender with the message.
6. Close socket and clean up Winsock on return; stop.

B. SENDER ALGORITHM
1. Initialize seq=0.
2. For each character, create frame "DATA <seq> <character>".
3. Initialize acknowledged=false.
4. Send frame and wait for a matching ACK, with at most three attempts.
5. If matching ACK arrives, mark acknowledged=true and exit retry loop.
6. If timeout or invalid ACK occurs, retry the same frame if attempts remain.
   If a different socket error occurs, terminate transmission.
7. If no matching ACK after three attempts, report failure and stop.
8. Otherwise toggle seq=1-seq and process the next character.
9. When all characters are acknowledged, display success and stop.

C. RECEIVER ALGORITHM
1. Bind socket to the local IP and port.
2. Initialize expected=0 and receivedData to an empty string.
3. Receive frame and source address; reject invalid frame format.
4. Extract sequence number and character.
5. If seq equals expected, append character and toggle expected.
6. If loss simulation is enabled and accepted seq=1, disable loss flag
   and skip ACK once, then return to step 3.
7. If seq differs from expected, discard duplicate data.
8. Send ACK containing received sequence number to source address.
9. Repeat from step 3 until stopped or a receiving error occurs.

Result: One Bit ARQ with ACK loss simulation, timeout, retransmission and
 duplicate detection is demonstrated over UDP using Wireshark.
*/
