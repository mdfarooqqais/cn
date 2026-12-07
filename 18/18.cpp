/*
 PRACTICAL 18 - TCP MULTITHREADED CHAT
 Beginner-friendly commented source for viva and practical.
 Aim: Send and receive text simultaneously using TCP and two threads.
 Original program logic is preserved.
*/

#include <iostream>  // cin, cout, endl: console input and output.
#include <string>    // string, getline(), empty(), size(), c_str().
#include <thread>    // thread: execute a function concurrently.
#include <atomic>    // atomic: safely share a variable between threads.
#include <winsock2.h> // Windows socket types and networking functions.
#include <ws2tcpip.h> // IPv4/IPv6 address conversion, e.g. inet_pton().
using namespace std; // Allows string, cout, thread etc. without std::.

const int PORT = 5009; // const prevents changing the TCP port number.

// Global shared flag: both threads can read and update it safely.
// atomic<bool> is a Boolean that supports atomic reads and writes.
// true means the chat should continue; false means it should stop.
// Unlike an ordinary shared bool, concurrent accesses do not cause a data race.
atomic<bool> running(true);

// ============================================================
// 1. RECEIVER FUNCTION (runs in a separate thread)
// ============================================================
// void = returns no value.
// Parameter: SOCKET sock is the already-connected TCP socket handle.
// A socket handle identifies a socket managed by the operating system.
void receiveMessages(SOCKET sock) {

    char buffer[1024]; // Array of 1024 bytes for incoming data.

    while (running) { // Repeatedly receive while the shared flag is true.

        // recv(socket, buffer, maximum bytes, flags)
        // sock: connected socket to receive from.
        // buffer: address of memory where incoming bytes will be stored.
        // sizeof(buffer) - 1: receive at most 1023 bytes, reserving 1 for '\0'.
        // 0: default receive behavior (blocking unless configured otherwise).
        // Return: positive = bytes received, 0 = graceful peer shutdown,
        // SOCKET_ERROR (-1) = failure.
        int n = recv(sock, buffer, sizeof(buffer) - 1, 0);

        if (n <= 0) { // Connection closed or a receive error occurred.
            if (running) // Avoid printing this during our own normal shutdown.
                cout << "\nPeer disconnected. Press Enter.\n";

            running = false; // Tell the main sending thread to stop.
            break; // Exit the nearest loop.
        }

        // n is the number of actual bytes received, not the buffer capacity.
        // '\0' is the null terminator, NOT the character '0'.
        buffer[n] = '\0';
        string message = buffer; // Convert null-terminated char array to string.

        if (message == "exit") { // == compares values (not assignment).
            cout << "\nPeer ended chat. Press Enter.\n";
            running = false; // Signal both threads to finish.
            break;
        }

        cout << "\nPeer: " << message << endl; // Print incoming chat text.
    }
}

// ============================================================
// 2. CHAT FUNCTION (main thread sends; worker thread receives)
// ============================================================
// Parameter sock: connected TCP socket, either accepted by the server
// or connected by the client. The same socket supports both directions.
void chat(SOCKET sock) {

    cout << "TCP Chat Started\n"; // \n prints a new line.
    cout << "Type exit to stop chat\n";

    // thread receiver(function, argument);
    // receiver: name of the thread object (not a function call).
    // receiveMessages: function the new thread executes.
    // sock: argument passed to that function's sock parameter.
    // The new thread starts immediately and may block in recv().
    // Meanwhile the main thread continues to the sending loop below.
    thread receiver(receiveMessages, sock);

    string message; // Stores one line typed by the local user.

    while (running) { // Atomic flag is checked before each iteration.

        cout << "You: "; // Display the input prompt.
        getline(cin, message); // Read an entire line, including spaces.
        // getline removes the newline delimiter from the stored string.
        // It can remain blocked until Enter is pressed, even if running changes.

        if (!running || !cin) // ! = NOT; || = logical OR.
            break; // Stop if peer ended chat or console input failed/ended.

        if (message.empty()) // empty() is true for a zero-length string.
            continue; // Skip this iteration and ask for another message.

        if (message.size() > 1023) { // size() returns the number of char bytes.
            cout << "Message too long\n";
            continue; // Do not send an oversized line.
        }

        // send(socket, data pointer, number of bytes, flags)
        // sock: connected socket; message.c_str(): pointer to string bytes.
        // message.size(): number of bytes to send (excludes null terminator).
        // 0: default send flags. Return: actual bytes accepted or SOCKET_ERROR.
        int n = send(sock, message.c_str(),
                     message.size(), 0);

        // (int) casts the size to int for comparison with send's return value.
        // A partial send is treated as failure in this simplified program.
        if (n != (int)message.size()) { // != means not equal.
            cout << "Sending failed\n";
            break;
        }

        if (message == "exit") // Send the exit message before stopping locally.
            break;
    }

    running = false; // Tell the receiver thread not to continue its loop.

    // shutdown(socket, how): disable communication without freeing the handle.
    // SD_BOTH disables both sending and receiving. This helps unblock recv().
    // The original code does not check shutdown's return value.
    shutdown(sock, SD_BOTH);

    // join() waits until the receiver thread finishes execution.
    // It prevents destruction of a still-joinable thread (which terminates
    // the program). It also ensures the socket is not closed too early.
    receiver.join();

    cout << "Chat ended\n";
}

// ============================================================
// 3. MAIN FUNCTION (setup, server/client selection and cleanup)
// ============================================================
// int = returns exit status (0 normally means success).
// argc: argument count, including the executable name.
// argv: array of C-style string pointers containing command-line arguments.
// Example: .\18.exe client 127.0.0.1
// argc = 3; argv[0] = executable; argv[1] = client; argv[2] = IP.
int main(int argc, char* argv[]) {

    if (argc < 2) { // Need at least executable name and mode.
        cout << "Enter server or client\n";
        return 1; // Exit early with nonzero status.
    }

    string mode = argv[1]; // Convert first user argument to C++ string.

    if (mode != "server" && mode != "client") { // && = logical AND.
        cout << "Invalid mode\n"; // Neither valid mode was selected.
        return 1;
    }

    // Initialize the Windows networking library before using sockets.
    WSADATA wsa; // Structure filled with Winsock implementation information.

    // WSAStartup(version, pointer to WSADATA).
    // MAKEWORD(2, 2) constructs the requested Winsock version 2.2.
    // &wsa obtains the memory address of wsa so Winsock can fill it.
    // WSAStartup returns 0 on success, nonzero on failure.
    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) {
        cout << "Winsock initialization failed\n";
        return 1;
    }

    // socket(address family, socket type, protocol).
    // AF_INET: IPv4; SOCK_STREAM: reliable byte-stream socket (TCP here).
    // 0: select the default protocol for this family and type (TCP).
    SOCKET sock = socket(AF_INET, SOCK_STREAM, 0);

    if (sock == INVALID_SOCKET) { // socket() failed to create a handle.
        cout << "Socket creation failed\n";
        WSACleanup(); // Release this successful Winsock initialization.
        return 1;
    }

    // sockaddr_in contains the IPv4 address, port and address family.
    // = {} initializes the structure's members to zero.
    sockaddr_in address = {};

    address.sin_family = AF_INET; // Select IPv4 addressing.
    // htons = host to network short: convert 16-bit port to network byte order.
    address.sin_port = htons(PORT);

    if (mode == "server") {
        // INADDR_ANY (0.0.0.0) binds to all local IPv4 interfaces.
        address.sin_addr.s_addr = INADDR_ANY;
    }
    else {

        string ip = "127.0.0.1"; // Loopback: same PC as the server.

        if (argc >= 3) // Optional destination IP supplied by user.
            ip = argv[2];

        // inet_pton(family, text address, output binary address pointer).
        // AF_INET: IPv4; ip.c_str(): null-terminated input string.
        // &address.sin_addr: where the binary IPv4 address is written.
        // Return 1 on success, 0 for invalid text, -1 for error.
        if (inet_pton(AF_INET, ip.c_str(),
                      &address.sin_addr) != 1) {

            cout << "Invalid IP address\n";
            closesocket(sock); // Release socket resources.
            WSACleanup(); // Release Winsock resources.
            return 1;
        }
    }

    // SERVER: create a listening socket, then accept one client.
    if (mode == "server") {

        // bind(socket, local address pointer, address size in bytes).
        // (sockaddr*)&address casts the IPv4 structure pointer to the generic
        // address pointer type expected by Winsock. sizeof gives its byte size.
        // listen(socket, backlog): enable incoming connections; backlog 1
        // requests a queue of one pending connection, not a count of threads.
        // || short-circuits: listen() is not called if bind() fails.
        if (bind(sock, (sockaddr*)&address,
                 sizeof(address)) == SOCKET_ERROR ||
            listen(sock, 1) == SOCKET_ERROR) {

            cout << "Bind or listen failed\n";
        }
        else {

            cout << "Waiting for client...\n";

            // accept(listening socket, peer address output, address length).
            // NULL, NULL: we do not request the remote address information.
            // Blocks until a client connects (or an error occurs).
            // Returns a NEW connected socket; sock remains the listening socket.
            SOCKET client = accept(sock, NULL, NULL);

            if (client == INVALID_SOCKET) {
                cout << "Accept failed\n";
            }
            else {

                cout << "Client connected\n";

                chat(client); // Pass connected socket as argument to chat().

                closesocket(client); // Close connected socket after thread joins.
            }
        }
    }

    // CLIENT: connect directly to the server's IP and port.
    else {

        // connect(socket, destination address pointer, address size).
        // Establishes the TCP connection (three-way handshake handled by TCP).
        // Returns 0 on success or SOCKET_ERROR on failure.
        if (connect(sock, (sockaddr*)&address,
                    sizeof(address)) == SOCKET_ERROR) {

            cout << "Connection failed\n";
        }
        else {

            cout << "Connected to server\n";

            chat(sock); // Use client's connected socket for both threads.
        }
    }

    closesocket(sock); // Close main socket (listener on server, connection on client).
    WSACleanup(); // Balance the earlier successful WSAStartup().

    return 0; // Normal program termination.
}

/*
============================================================
PRACTICAL EXECUTION AND WIRESHARK
============================================================
1. Open PowerShell and navigate to practical folder:
   cd D:\cn_exam_practical\14_th
2. Compile:
   g++ -std=c++14 18.cpp -o 18.exe -lws2_32 -pthread
   -std=c++14 selects C++14; -o names the executable;
   -lws2_32 links Winsock; -pthread enables thread support where applicable.
3. Wireshark: select Adapter for loopback traffic capture, start capture.
   Display filter: tcp.port == 5009
4. Terminal 1: .\18.exe server
5. Terminal 2: .\18.exe client
   Optional: .\18.exe client 127.0.0.1
6. Type messages on both sides. Type exit on either side to stop.
   Press Enter on the other side if its console input is waiting.
7. Observe SYN, SYN-ACK, ACK, chat payload and connection termination.
   Right-click a packet -> Follow -> TCP Stream.
8. Stop capture and save as chat_capture.pcapng.
9. Restart both processes for another chat.

============================================================
DRY RUN
============================================================
Server binds to port 5009 and listens. Client connects to 127.0.0.1:5009.
Server accept() returns a connected socket. Each process calls chat().
Each process now has a main sending thread and a receiving worker thread.
Client types Hello and presses Enter. send() sends 5 bytes (not the newline).
If server recv() returns those 5 bytes together, its buffer holds Hello.
Server adds '\0' at index 5 and prints Peer: Hello.
Server can type Hi while its receiving thread is waiting for more bytes.
Client types exit. If received as a complete message, server sets running
false; its main thread exits after Enter if blocked. Each side shuts down,
joins the worker and closes its socket.

============================================================
IMPORTANT LIMITATIONS OF THE ORIGINAL CLASSROOM PROGRAM
============================================================
- TCP is a byte stream, not a message protocol. One send() does not always
  equal one recv(). Messages may be split or combined. The original code
  has no delimiter or length prefix, so even exit detection is not guaranteed.
  A robust version would add framing and accumulate received bytes.
- send() can accept fewer bytes than requested; this program treats that as
  failure rather than looping to send the remaining bytes.
- The receiver converts via a null-terminated string; embedded zero bytes
  would truncate it. This is intended for ordinary text chat.
- atomic<bool> protects the flag, not console output. Prompts and incoming
  messages can appear interleaved. getline() is not cancelled by running=false.
- A server accepts only one chat per process. It binds all interfaces, so use
  only on a trusted network; there is no authentication or encryption.
- This source was not execution-tested on Windows in this environment.

============================================================
QUICK VIVA QUESTIONS AND ANSWERS
============================================================
1. TCP? Transmission Control Protocol; reliable, ordered byte stream.
2. Multithreading? Multiple threads of execution within one process.
3. Why two threads? Sending and receiving can progress independently.
4. Main thread? Reads keyboard input and sends it.
5. Receiver thread? Waits for incoming bytes and prints them.
6. Atomic variable? Allows safe concurrent reads/writes of the stop flag.
7. Full duplex? Both peers can send and receive concurrently.
8. Why getline? Reads a whole line including spaces.
9. Why buffer size minus one? Reserve space for null termination.
10. What does recv return? Bytes received, zero on graceful close, or error.
11. What does send return? Number of bytes accepted or error.
12. Why join? Wait for thread completion before cleanup.
13. Why shutdown? Disable socket directions and help release blocking receive.
14. shutdown vs closesocket? Disable communication vs release socket handle.
15. bind vs connect? Assign local address vs establish remote connection.
16. listen vs accept? Enable incoming connections vs obtain a connected socket.
17. Why two server sockets? Listener waits for connections; accepted socket chats.
18. AF_INET? IPv4 address family.
19. SOCK_STREAM? Stream socket, TCP in this program.
20. htons? Convert port to network byte order.
21. Loopback? 127.0.0.1 refers to the local machine.
22. Port? 5009 identifies this chat service.
23. Is one send one recv? No; TCP has no application message boundaries.
24. Why Press Enter? Main thread may be blocked in getline().
25. TCP handshake? SYN, SYN-ACK, ACK.

============================================================
ALGORITHMS (AT THE END)
============================================================
A. MAIN ALGORITHM
1. Start and read command-line mode.
2. Validate mode; initialize Winsock 2.2.
3. Create an IPv4 TCP socket and set port 5009.
4. If server: set INADDR_ANY, bind, listen and accept one client.
5. If client: set destination IP and connect to server.
6. Call chat() with the connected socket if setup succeeds.
7. Close sockets, clean up Winsock and stop.

B. CHAT / SENDING ALGORITHM
1. Start receiving thread using the connected socket.
2. While running is true, read a full line from the console.
3. Stop on input failure or if running became false.
4. Skip empty or oversized messages.
5. Send the message; stop on failure or if message is exit.
6. Set running to false and shut down both socket directions.
7. Join the receiving thread and print Chat ended.

C. RECEIVING ALGORITHM
1. Allocate a 1024-byte buffer.
2. While running is true, receive up to 1023 bytes.
3. If recv returns zero or error, set running false and stop.
4. Append null terminator and convert buffer to string.
5. If message is exit, set running false and stop.
6. Otherwise display the peer's message and repeat.
*/
