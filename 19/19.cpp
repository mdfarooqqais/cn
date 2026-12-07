/*
PRACTICAL 19 - UDP MULTITHREADED CHAT
Fully commented source for practical and viva preparation.

PURPOSE: Two peers exchange messages using UDP. Each process has a
main thread for sending and a separate receiver thread for receiving.
Both can run on one PC using different ports and the loopback IP.

A parameter is a variable declared in a function definition.
An argument is the actual value supplied when calling that function.
Example: SOCKET sock is a parameter of receiveMessages(); the socket
handle supplied in thread receiver(receiveMessages, sock) is an argument.
*/

#include <iostream>   // cout, cin and endl: console output/input
#include <string>     // string, getline(), c_str(), size(), empty()
#include <thread>     // thread: run a function concurrently
#include <atomic>     // atomic: safely share a flag between threads
#include <cstdlib>    // atoi(): convert C-style text to an integer
#include <winsock2.h> // Windows socket functions, types and constants
#include <ws2tcpip.h> // inet_pton(): convert textual IP to binary
using namespace std; // Use standard library names without std:: prefix.

// Global flag: true means chat is active; false means stop.
// atomic<bool> permits concurrent reads/writes without a data race on this flag.
// Both threads access the SAME flag within one process, not across processes.
atomic<bool> running(true);

// ============================================================
// RECEIVER FUNCTION (runs in a separate thread)
// ============================================================
// void: this function returns no value.
// SOCKET: Windows type representing a socket handle.
// sock: parameter containing the already created and bound UDP socket.
void receiveMessages(SOCKET sock) {

    char buffer[4096]; // Temporary array of 4096 bytes for incoming data.

    while (running) { // Read the atomic flag; repeat while it is true.

        // recvfrom() receives one UDP datagram.
        // Argument 1: sock = socket to receive from.
        // Argument 2: buffer = destination memory for incoming bytes.
        // Argument 3: sizeof(buffer)-1 = maximum 4095 bytes to receive.
        // Reserve one byte for the null terminator '\0'.
        // Argument 4: 0 = normal receiving, no special flags.
        // Argument 5: NULL = do not store the sender's address.
        // Argument 6: NULL = no sender address length is needed.
        // Return value: actual received byte count or SOCKET_ERROR on failure.
        int n = recvfrom(sock, buffer, sizeof(buffer) - 1,
                         0, NULL, NULL);

        if (n == SOCKET_ERROR) { // == compares values; it does not assign.

            // WSAGetLastError() returns the latest Winsock error in this thread.
            // WSAETIMEDOUT means no packet arrived during the receive timeout.
            if (WSAGetLastError() == WSAETIMEDOUT)
                continue; // Skip the rest of this iteration and check running again.

            cout << "\nReceiving failed\n"; // Other socket errors are reported.
            running = false; // Tell the sending thread that chat should stop.
            break; // Exit the receiver's while loop.
        }

        buffer[n] = '\0'; // Add a null terminator after the received bytes.
        string message = buffer; // Convert the null-terminated array to a string.

        if (message == "exit") { // Check whether peer sent the exit command.
            cout << "\nPeer ended chat. Press Enter.\n";
            running = false; // Notify main thread to stop sending.
            break; // End receiver loop (and then the function/thread).
        }

        cout << "\nPeer: " << message << endl; // Display received message.
        // endl inserts a newline and flushes the output stream.
    }
}

// ============================================================
// MAIN FUNCTION (main thread, setup and sending)
// ============================================================
// int: main returns an integer exit status to the operating system.
// argc: number of command-line arguments, including the executable name.
// argv: array of pointers to null-terminated argument strings.
// Example: .\19.exe 5010 5011
// argc = 3, argv[0] = executable, argv[1] = "5010", argv[2] = "5011".
// Optional: argv[3] = peer IPv4 address if supplied.
int main(int argc, char* argv[]) {

    if (argc < 3) { // At least executable name and two port arguments needed.
        cout << "Enter local port and peer port\n";
        return 1; // End program with a nonzero error status.
    }

    // atoi() converts numeric text (e.g. "5010") into integer 5010.
    int localPort = atoi(argv[1]); // Port on which THIS peer receives messages.
    int peerPort = atoi(argv[2]); // Destination port of the OTHER peer.

    // || means logical OR: true if any condition is true.
    // UDP port field is 16 bits (0-65535); this program excludes port 0.
    if (localPort <= 0 || localPort > 65535 ||
        peerPort <= 0 || peerPort > 65535) {

        cout << "Invalid port number\n";
        return 1;
    }

    // Initialize Winsock (Windows networking library).
    WSADATA wsa; // Structure filled with information about Winsock.

    // WSAStartup(version, pointer to WSADATA).
    // MAKEWORD(2, 2) requests Winsock version 2.2.
    // &wsa = memory address of wsa, so Winsock can fill the structure.
    // Return value 0 means success; != means not equal.
    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) {
        cout << "Winsock initialization failed\n";
        return 1;
    }

    // socket(address family, socket type, protocol).
    // AF_INET = IPv4; SOCK_DGRAM = datagram socket.
    // 0 = choose default protocol for this combination (UDP).
    SOCKET sock = socket(AF_INET, SOCK_DGRAM, 0);

    if (sock == INVALID_SOCKET) { // Check whether creation failed.
        cout << "Socket creation failed\n";
        WSACleanup(); // Release the successful Winsock initialization.
        return 1;
    }

    // Local address: where this program receives packets.
    sockaddr_in local = {}; // IPv4 address structure; {} initializes fields to zero.

    local.sin_family = AF_INET; // Address family is IPv4.
    local.sin_port = htons(localPort); // Convert port to network byte order.
    // htons = host to network short (16-bit conversion, big-endian on network).
    local.sin_addr.s_addr = INADDR_ANY; // Bind to all local IPv4 interfaces.
    // Dot operator . accesses structure members, including nested structures.
    // INADDR_ANY is a local wildcard address, NOT the peer destination.

    // Peer IP address: where outgoing packets should go.
    string peerIP = "127.0.0.1"; // Loopback IP: packets stay on this computer.

    if (argc >= 4) // If an optional IP argument was provided...
        peerIP = argv[3]; // Use that IP instead of loopback.

    sockaddr_in peer = {}; // Destination IPv4 address structure.

    peer.sin_family = AF_INET;
    peer.sin_port = htons(peerPort); // Destination port in network byte order.

    // inet_pton(family, source text, destination binary address).
    // AF_INET: parse an IPv4 address.
    // peerIP.c_str(): pointer to null-terminated IP text.
    // &peer.sin_addr: memory where converted binary address is stored.
    // Returns 1 on success, 0 for invalid text, -1 for an error.
    if (inet_pton(AF_INET, peerIP.c_str(),
                  &peer.sin_addr) != 1) {

        cout << "Invalid IP address\n";
        closesocket(sock); // Release the socket handle.
        WSACleanup(); // Release Winsock initialization.
        return 1;
    }

    // bind(socket, local address pointer, address structure size in bytes).
    // (sockaddr*)&local: cast IPv4-specific pointer to generic address pointer.
    // sizeof(local): number of bytes in the address structure.
    // Binding reserves a local endpoint for receiving UDP datagrams.
    if (bind(sock, (sockaddr*)&local,
             sizeof(local)) == SOCKET_ERROR) {

        cout << "Bind failed\n"; // Example: local port is already in use.
        closesocket(sock);
        WSACleanup();
        return 1;
    }

    // DWORD: Windows unsigned 32-bit integer type.
    DWORD timeout = 500; // Receive timeout in milliseconds (half a second).

    // setsockopt(socket, level, option, value pointer, value size).
    // SOL_SOCKET: option applies at the socket level.
    // SO_RCVTIMEO: configure timeout for blocking receive operations.
    // (char*)&timeout: pointer cast required by Winsock's API.
    // sizeof(timeout): number of bytes in the timeout value.
    // This lets recvfrom periodically return so the thread can check running.
    if (setsockopt(sock, SOL_SOCKET, SO_RCVTIMEO,
                   (char*)&timeout, sizeof(timeout))
                   == SOCKET_ERROR) {

        cout << "Timeout setup failed\n";
        closesocket(sock);
        WSACleanup();
        return 1;
    }

    // Create and start a new thread.
    // thread = standard library class; receiver = thread object name.
    // receiveMessages = function to execute; sock = argument for that function.
    // The function runs concurrently with the remaining main() code.
    thread receiver(receiveMessages, sock);

    cout << "UDP Chat Started\n";
    cout << "Type exit to stop chat\n";

    string message; // Holds the text entered by the local user.

    while (running) { // Main thread repeatedly reads and sends messages.

        cout << "You: ";
        getline(cin, message); // Read the full line, including spaces.
        // cin >> message would normally stop at the first whitespace.

        // ! means logical NOT. !cin tests whether input stream has failed.
        // Check running again because receiver may have stopped during input.
        if (!running || !cin)
            break;

        if (message.empty()) // empty() returns true when string has no bytes.
            continue; // Ignore blank messages.

        if (message.size() > 4095) { // size() gives string length in bytes.
            cout << "Message too long\n";
            continue; // Keep message within the receiver's buffer capacity.
        }

        // sendto() transmits one UDP datagram to the specified destination.
        // 1: sock = socket used to send (already bound to localPort).
        // 2: message.c_str() = pointer to message bytes.
        // 3: message.size() = number of bytes to send, excluding terminator.
        // 4: 0 = normal sending, no special flags.
        // 5: (sockaddr*)&peer = destination IP and port structure pointer.
        // 6: sizeof(peer) = size of destination address structure in bytes.
        // Returns number of bytes sent or SOCKET_ERROR; success is not proof
        // that the destination received the message.
        int n = sendto(sock, message.c_str(),
                       message.size(), 0,
                       (sockaddr*)&peer, sizeof(peer));

        if (n == SOCKET_ERROR) {
            cout << "Sending failed\n";
            break;
        }

        if (message == "exit") // Send exit first, then end local sending loop.
            break;
    }

    running = false; // Tell receiver thread to stop.

    // join() waits until receiver thread finishes execution.
    // The receive timeout prevents indefinite waiting in recvfrom if idle.
    receiver.join();

    closesocket(sock); // Safe to release socket after the thread has finished.
    WSACleanup(); // Release networking resources for this initialization.

    cout << "Chat ended\n";

    return 0; // Normal program termination.
}

/*
============================================================
PRACTICAL EXECUTION AND WIRESHARK
============================================================
1. Open PowerShell:
   cd D:\cn_exam_practical\15_th
2. Compile:
   g++ -std=c++14 19.cpp -o 19.exe -lws2_32 -pthread
   -std=c++14 selects C++14; -o names the output executable.
   -lws2_32 links Winsock; -pthread enables thread support on suitable MinGW.
3. Start Wireshark on "Adapter for loopback traffic capture".
   Display filter: udp.port == 5010 || udp.port == 5011
4. Terminal 1: .\19.exe 5010 5011
5. Terminal 2: .\19.exe 5011 5010
6. Send messages in both directions. Type exit to stop chat.
   Press Enter in the other terminal if it is waiting for input.
   If the exit datagram is lost, type exit in both terminals.
7. Observe UDP ports and payloads. Follow -> UDP Stream.
8. Save capture as udp_chat_capture.pcapng.

============================================================
DRY RUN: TWO PEERS ON ONE COMPUTER
============================================================
Peer 1: localPort=5010, peerPort=5011, peerIP=127.0.0.1.
Peer 2: localPort=5011, peerPort=5010, peerIP=127.0.0.1.

Peer 1 types Hello.
  sendto sends 5 bytes from port 5010 to port 5011.
  Peer 2 recvfrom returns n=5; buffer[5]='\0'; message="Hello".
  Peer 2 prints Peer: Hello.
Peer 2 types Hi.
  sendto sends 2 bytes from port 5011 to port 5010.
  Peer 1 prints Peer: Hi.
Peer 1 types exit.
  Peer 1 sends exit, then sets running=false and joins its thread.
  If delivered, Peer 2's receiver sets its own running=false.
  Peer 2 may need Enter to unblock getline, then joins and closes.

============================================================
QUICK VIVA QUESTIONS AND ANSWERS
============================================================
1. UDP full form? User Datagram Protocol.
2. Why multithreading? Sending and receiving can proceed independently.
3. Why atomic<bool>? Both threads safely read/write the shared flag.
4. Why different local ports? Each process needs its own receiving endpoint.
5. Why reverse ports? Each peer's destination is the other's local port.
6. What is loopback? 127.0.0.1 routes communication within the same PC.
7. What is bind()? Assign a local IP and port to a socket.
8. Why no listen/accept? UDP is connectionless.
9. Why no connect()? sendto specifies the destination each time.
10. What is htons()? Convert a 16-bit host value to network byte order.
11. Why 4095 instead of 4096? Reserve one byte for the null terminator.
12. Why timeout 500 ms? Let the receiver periodically check the stop flag.
13. Does timeout mean peer disconnected? No, only no datagram arrived in time.
14. What does join do? Wait for the receiver thread to finish.
15. Why close after join? Avoid releasing a socket while receiver uses it.
16. What is full duplex? Both peers can send and receive concurrently.
17. UDP vs TCP? UDP preserves datagram boundaries but does not guarantee delivery,
    ordering or duplicate suppression. TCP provides a reliable ordered byte stream.
18. Does successful sendto guarantee delivery? No.
19. Is exit guaranteed to arrive? No, it is an ordinary UDP datagram.
20. Is 500 ms a retransmission timer? No. It is only a receive timeout.
21. Is this a client/server program? Both peers use the same symmetric code.
22. What are the UDP header fields? Source port, destination port, length, checksum.
23. UDP header size? 8 bytes.
24. What is a pointer? A variable/value representing a memory address.
25. Why getline? Read a full line including spaces.

CLASSROOM LIMITATIONS (original logic intentionally retained)
- No delivery acknowledgment, retransmission or ordering mechanism.
- recvfrom ignores the sender address, so unrelated packets can be accepted.
- Embedded null bytes truncate displayed messages; intended for console text.
- A lost exit packet does not automatically stop the other peer.
- getline may block until Enter is pressed even after running becomes false.
- atoi does not strictly validate numeric text; port range check is basic.
- Concurrent console output may interleave. Atomic flag does not lock cout.
- INADDR_ANY exposes the bound port on available local interfaces, subject
  to firewall rules. For this practical use loopback on a trusted computer.

============================================================
ALGORITHMS (AT THE END)
============================================================
A. MAIN / SENDER ALGORITHM
1. Start program and check the command-line argument count.
2. Read and validate local and peer port numbers.
3. Initialize Winsock version 2.2.
4. Create an IPv4 UDP socket.
5. Fill local address with local port and INADDR_ANY.
6. Fill peer address with peer port and default or supplied IP.
7. Bind the socket to the local address.
8. Set socket receive timeout to 500 milliseconds.
9. Start a separate receiver thread using the same socket.
10. While running is true, read a complete line from the user.
11. Stop if running is false or input fails; skip blank/oversized lines.
12. Send the line to the peer using sendto().
13. If sending fails or the message is exit, leave the loop.
14. Set running to false and join the receiver thread.
15. Close socket, clean up Winsock, print Chat ended and stop.

B. RECEIVER ALGORITHM
1. Allocate a 4096-byte receive buffer.
2. While running is true, call recvfrom() for up to 4095 bytes.
3. If receive times out, restart the loop and check running.
4. If another receive error occurs, set running=false and stop.
5. Add a null terminator after the received bytes.
6. Convert the buffer to a string.
7. If the string is exit, notify the user, set running=false and stop.
8. Otherwise display the peer's message and repeat from step 2.
9. Return from function, ending the receiver thread.
*/
