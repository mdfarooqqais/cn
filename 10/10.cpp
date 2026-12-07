/*
 PRACTICAL 10 - TCP HELLO COMMUNICATION AND FILE TRANSFER
 Beginner-friendly viva and practical notes.

 TCP = Transmission Control Protocol. It provides a reliable, ordered
 byte stream. Unlike UDP, TCP requires a connection before data transfer.
 This program uses one computer as both server and client by default.
 All comments are explanations; they do not execute.
*/

#include <iostream>   // cout, endl: display messages on the console.
#include <fstream>    // ifstream and ofstream: read and write files.
#include <string>     // string: store and manipulate text.
#include <winsock2.h> // Windows socket types and networking functions.
#include <ws2tcpip.h> // Additional networking functions such as inet_pton().
using namespace std;  // Use standard names without writing std:: each time.

const int PORT = 5005; // const means this integer cannot be changed.

// ================================================================
// 1. SEND COMPLETE DATA
// ================================================================
// bool: returns true for success or false for failure.
// sock: socket through which bytes are sent.
// const char* data: pointer to the first byte; this function cannot
// modify bytes through this pointer. * declares a pointer here.
// size: number of bytes to send (not necessarily a whole file).
// TCP send() may accept fewer bytes than requested, so we use a loop.
bool sendAll(SOCKET sock, const char* data, int size) {

    int total = 0; // Number of bytes accepted by send() so far.

    while (total < size) { // Continue until all requested bytes are sent.

        // send(socket, starting address, byte count, flags)
        // data + total: pointer arithmetic; skip already sent bytes.
        // size - total: number of bytes still remaining.
        // 0: no special flags. n: number of bytes accepted or error.
        int n = send(sock, data + total, size - total, 0);

        if (n <= 0) // No progress or socket error.
            return false; // Stop this function and report failure.

        total += n; // Same as total = total + n.
    }

    return true; // All requested bytes accepted by the TCP stack.
    // This alone does not prove that the remote application saved them.
}

// ================================================================
// 2. RECEIVE TEXT MESSAGE
// ================================================================
// Returns a string containing the complete message.
// sock: connected socket from which we receive bytes.
string receiveText(SOCKET sock) {

    char buffer[1024]; // Temporary array capable of holding 1024 bytes.
    string message;   // Initially empty; accumulates the received text.
    int n;            // Number of bytes received in each call.

    // recv(socket, destination buffer, maximum bytes, flags).
    // sizeof(buffer) gives the capacity of this array in bytes.
    // n = recv(...) assigns the result before testing whether it is > 0.
    // TCP may split or combine sends; one recv is not one message.
    // recv returns 0 when the peer has gracefully finished sending.
    while ((n = recv(sock, buffer, sizeof(buffer), 0)) > 0) {

        message.append(buffer, n); // Append exactly n bytes, not a C string.
    }

    if (n == SOCKET_ERROR) { // Winsock reports an error using this constant.
        cout << "Receiving failed\n"; // \n starts a new output line.
        return ""; // Return an empty string on failure.
    }

    return message; // Return accumulated text to the caller.
}

// ================================================================
// 3. RECEIVE FILE
// ================================================================
// client: connected socket returned by accept(), not the listening socket.
// Returns a status message for the server to send back to the client.
string receiveFile(SOCKET client) {

    // ofstream = output file stream. Opens/creates the destination file.
    // ios::binary preserves exact bytes, including Windows line endings.
    // Existing received_file.txt is overwritten by this program.
    ofstream file("received_file.txt", ios::binary);

    if (!file) // ! means NOT; checks whether opening the stream failed.
        return "Cannot create file";

    char buffer[1024]; // Temporary storage for each chunk of file bytes.
    int n;            // Number of bytes in the current chunk.
    long long total = 0; // Large integer used to count total file bytes.

    // Receive repeatedly until the client finishes sending or an error occurs.
    while ((n = recv(client, buffer, sizeof(buffer), 0)) > 0) {

        file.write(buffer, n); // Write exactly n bytes to the output file.

        if (!file) // Test the file stream after writing.
            return "File writing failed";

        total += n; // Update the total byte count.
    }

    file.close(); // Flush and close the file stream.

    if (n == SOCKET_ERROR || !file) // || means logical OR.
        return "File transfer failed"; // Receive or file stream error.

    cout << "Bytes received: " << total << endl; // endl adds newline and flushes.

    return "File received successfully"; // Status text, not a TCP-level ACK.
}

// ================================================================
// 4. SEND FILE
// ================================================================
// sock: connected TCP socket. filename: path of the file to read.
// Returns true if all file bytes were accepted by sendAll().
bool sendFile(SOCKET sock, string filename) {

    ifstream file(filename, ios::binary); // Input file stream; read exact bytes.

    if (!file) { // File could not be opened (missing or inaccessible).
        cout << "File not found\n";
        return false;
    }

    // Send the single-byte application header F, meaning file mode.
    // Arguments: socket, pointer to literal "F", number of bytes (1).
    // The terminating null character of the literal is NOT sent.
    if (!sendAll(sock, "F", 1)) {
        cout << "Sending failed\n";
        return false;
    }

    char buffer[1024]; // Read up to 1024 bytes at a time.
    long long total = 0; // Count actual file bytes, excluding the F header.

    // read(buffer, count) tries to read count bytes into the buffer.
    // It may fail at EOF even after reading a final partial chunk.
    // gcount() gives the number of bytes read by the last read().
    // OR condition ensures a final partial chunk is also transmitted.
    while (file.read(buffer, sizeof(buffer)) ||
           file.gcount() > 0) {

        int n = file.gcount(); // Actual bytes read (at most 1024).

        if (!sendAll(sock, buffer, n)) { // Send the complete current chunk.
            cout << "File sending failed\n";
            return false;
        }

        total += n; // Add the current chunk size to total.
    }

    // bad() indicates a serious stream error; eof() indicates end of file.
    // A normal final short read sets EOF; other failures are not accepted.
    if (file.bad() || !file.eof()) {
        cout << "File reading failed\n";
        return false;
    }

    cout << "Bytes sent: " << total << endl;

    return true; // Local send completed; stream closes automatically on return.
}

// ================================================================
// 5. SERVER FUNCTION
// ================================================================
// void means the function does not return a value.
// sock: listening TCP socket; address: local IP and port to bind.
// sockaddr_in is a structure used for IPv4 socket addresses.
void server(SOCKET sock, sockaddr_in address) {

    // bind(socket, pointer to address, size of address structure).
    // &address obtains the memory address of address.
    // (sockaddr*) casts that pointer to the generic type Winsock expects.
    // listen(socket, backlog) makes socket ready for incoming connections.
    // 5 is a requested pending-connection queue size, not a client limit.
    // || short-circuits: listen is not called if bind already failed.
    if (bind(sock, (sockaddr*)&address,
             sizeof(address)) == SOCKET_ERROR ||
        listen(sock, 5) == SOCKET_ERROR) {

        cout << "Bind or listen failed\n";
        return; // Exit this void function.
    }

    cout << "Server started\n";

    while (true) { // Keep accepting clients until stopped or an error occurs.

        // accept(listening socket, peer address pointer, address length pointer).
        // NULL, NULL: we do not request the client's IP/port information.
        // Returns a NEW connected socket; original socket remains listening.
        SOCKET client = accept(sock, NULL, NULL);

        if (client == INVALID_SOCKET) { // accept() failed.
            cout << "Accept failed\n";
            break; // Exit the nearest loop.
        }

        char mode; // One-byte application header: H or F.
        string reply; // Text response that will be sent back to the client.

        // &mode: address of the variable where recv stores the byte.
        // 1: read exactly one byte at most; 0: default flags.
        // != means not equal. A result other than 1 is not a valid header.
        if (recv(client, &mode, 1, 0) != 1) {
            closesocket(client); // Close this connection, not the listener.
            continue; // Go back to accept the next connection.
        }

        // Single quotes denote a character; double quotes denote a string.
        if (mode == 'H') { // == compares values; H means Hello mode.

            string message = receiveText(client); // Read text until peer EOF.

            cout << "Client: " << message << endl;

            reply = "Hello from Server!"; // Prepare the response.
        }

        else if (mode == 'F') { // F means file transfer mode.

            reply = receiveFile(client); // Save file and collect status text.
        }
        else { // Unknown application header.

            reply = "Invalid request";
        }

        cout << reply << endl; // Display the response locally.

        // c_str() returns a pointer to the string's character data.
        // size() returns its length; the terminating null is not transmitted.
        if (!sendAll(client, reply.c_str(), reply.size()))
            cout << "Sending failed\n";

        closesocket(client); // Close connection; client can observe EOF.
    }
}

// ================================================================
// 6. CLIENT FUNCTION
// ================================================================
// sock: TCP socket already connected to the server.
// mode: "hello" or "file". filename: file path (unused for hello).
void client(SOCKET sock, string mode, string filename) {

    if (mode == "hello") {

        // First H is the application header; remaining text is the message.
        // Server removes the first byte, so it displays Hello from Client!
        string message = "HHello from Client!";

        if (!sendAll(sock, message.c_str(), message.size())) {
            cout << "Sending failed\n";
            return;
        }

        cout << "Client: Hello from Client!\n";
    }
    else { // main() already validates that other client mode is file.

        if (!sendFile(sock, filename)) // Send F header and file contents.
            return; // Stop if the transfer failed locally.
    }

    // shutdown(socket, how) disables a selected direction of communication.
    // SD_SEND: no more bytes will be sent, but receiving is still allowed.
    // This TCP half-close tells the server that the request/file is finished.
    // Without it, server recv() could wait while client waits for the reply.
    if (shutdown(sock, SD_SEND) == SOCKET_ERROR) {
        cout << "Shutdown failed\n";
        return;
    }

    string reply = receiveText(sock); // Wait for server response and EOF.

    if (reply.empty()) // empty() returns true if the string has no characters.
        cout << "No response received\n";
    else
        cout << "Server: " << reply << endl;
}

// ================================================================
// 7. MAIN FUNCTION - PROGRAM ENTRY POINT
// ================================================================
// argc: number of command-line arguments including executable name.
// argv: array of pointers to argument strings (char* argv[]).
// Example: .\10.exe file sample.txt
// argc=3; argv[0]=.\10.exe; argv[1]=file; argv[2]=sample.txt.
// int return type: 0 usually means success, nonzero indicates failure.
int main(int argc, char* argv[]) {

    if (argc < 2) { // Mode argument is missing.
        cout << "tcp.exe server\n";
        cout << "tcp.exe hello\n";
        cout << "tcp.exe file sample.txt\n";
        return 1; // End program with a nonzero status.
    }

    string mode = argv[1]; // Convert the mode argument to a C++ string.

    // && means logical AND. Reject everything except server, hello,
    // or file with at least one additional argument (filename).
    if (mode != "server" && mode != "hello" &&
        !(mode == "file" && argc >= 3)) {

        cout << "Invalid command\n";
        return 1;
    }

    WSADATA wsa; // Structure that receives Winsock initialization details.

    // WSAStartup(version, pointer to WSADATA).
    // MAKEWORD(2, 2) constructs the requested Winsock version 2.2.
    // &wsa lets Winsock write initialization details into wsa.
    // Returns 0 on success; nonzero is an error code.
    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) {
        cout << "Winsock initialization failed\n";
        return 1;
    }

    // socket(address family, socket type, protocol).
    // AF_INET = IPv4. SOCK_STREAM = ordered byte stream (TCP here).
    // 0 selects the default protocol for this family/type combination.
    // SOCKET is the Windows type representing a socket handle.
    SOCKET sock = socket(AF_INET, SOCK_STREAM, 0);

    if (sock == INVALID_SOCKET) { // Socket creation failed.
        cout << "Socket creation failed\n";
        WSACleanup(); // Release Winsock initialization resources.
        return 1;
    }

    sockaddr_in address = {}; // Initialize all structure members to zero.

    address.sin_family = AF_INET; // Dot accesses a structure member.
    address.sin_port = htons(PORT); // Host TO Network Short: port byte order.

    if (mode == "server") {

        // INADDR_ANY binds to all local IPv4 interfaces, not just loopback.
        address.sin_addr.s_addr = INADDR_ANY;

        server(sock, address); // Function call: sock/address are arguments.
    }

    else { // Hello or file client mode.

        string ip = "127.0.0.1"; // Loopback: this same computer by default.
        string filename; // Empty until a file argument is supplied.

        if (mode == "hello" && argc >= 3)
            ip = argv[2]; // Optional IP: .\10.exe hello 127.0.0.1

        if (mode == "file") {

            filename = argv[2]; // File path supplied on the command line.

            if (argc >= 4)
                ip = argv[3]; // Optional IP after filename.
        }

        // inet_pton(family, text IP pointer, destination binary address).
        // Converts a readable IPv4 address into network binary form.
        // Returns 1 on success, 0 for invalid text, -1 for an API error.
        if (inet_pton(AF_INET, ip.c_str(),
                      &address.sin_addr) != 1) {

            cout << "Invalid IP address\n";
        }
        // connect(socket, server address pointer, structure size).
        // Establishes the TCP connection (three-way handshake).
        // The OS normally assigns an ephemeral local client port.
        else if (connect(sock, (sockaddr*)&address,
                         sizeof(address)) == SOCKET_ERROR) {

            cout << "Connection failed\n";
        }
        else {

            client(sock, mode, filename); // Run selected client operation.
        }
    }

    closesocket(sock); // Release the socket handle (listener or client).
    WSACleanup(); // Balance the successful WSAStartup() call.

    return 0; // End program; some operational errors above also reach here.
}

/*
====================================================================
 PRACTICAL EXECUTION (WINDOWS POWERSHELL)
====================================================================
1. cd D:\cn_exam_practical\8_th
2. g++ -std=c++14 10.cpp -o 10.exe -lws2_32
   -std=c++14 selects C++14; -o names output; -lws2_32 links Winsock.
3. "Hello, this is a sample file." | Set-Content sample.txt
4. Wireshark: Adapter for loopback traffic capture; start capture.
   Display filter: tcp.port == 5005
5. Terminal 1: .\10.exe server
6. Terminal 2: .\10.exe hello
   Then:       .\10.exe file sample.txt
   Optional:   .\10.exe hello 127.0.0.1
               .\10.exe file sample.txt 127.0.0.1
7. Get-Content sample.txt
   Get-Content received_file.txt
   Get-FileHash sample.txt
   Get-FileHash received_file.txt
   Matching hashes are strong evidence of identical contents.
8. Observe SYN, SYN-ACK, ACK, data and FIN/ACK in Wireshark.
   Right-click a packet -> Follow -> TCP Stream.
9. Save capture as tcp_capture.pcapng; stop server with Ctrl+C.

====================================================================
 QUICK VIVA QUESTIONS AND ANSWERS
====================================================================
Q1. What is TCP? Reliable, ordered, connection-oriented byte stream.
Q2. What is a socket? An OS-managed endpoint for network communication.
Q3. What is a port? A transport-layer number identifying an endpoint/service.
Q4. What is loopback? 127.0.0.1 refers to this computer.
Q5. Why SOCK_STREAM? It requests stream communication, TCP for IPv4 here.
Q6. Why bind? Assign local IP and port to the listening socket.
Q7. Why listen? Prepare the TCP socket for incoming connections.
Q8. Why accept? Obtain a new connected socket for one client.
Q9. Why connect? Establish a TCP connection to the server.
Q10. Three-way handshake? SYN, SYN-ACK, ACK.
Q11. Why sendAll? send() can accept fewer bytes than requested.
Q12. Why recv in a loop? TCP does not preserve application message boundaries.
Q13. What does recv return? Positive byte count, 0 for graceful EOF,
     or SOCKET_ERROR for an error.
Q14. Why H and F? One-byte application protocol headers identify requests.
Q15. Why HHello? First H is the header, second H starts the text Hello.
Q16. Why shutdown(SD_SEND)? Signal end of request while still receiving reply.
Q17. shutdown vs closesocket? Half-close stops one direction; closesocket
     releases the socket handle.
Q18. Why ios::binary? Avoid text-mode byte conversions.
Q19. Why gcount()? Obtain actual byte count, especially final partial chunk.
Q20. Why htons()? Convert port to network byte order (big-endian).
Q21. Why inet_pton()? Convert textual IP to binary network representation.
Q22. Why sizeof(buffer)? Obtain the maximum number of bytes buffer can hold.
Q23. Parameter vs argument? Parameter is declared by the function; argument
     is the actual value supplied when calling it.
Q24. Is the reply a TCP ACK? No. It is an application-level status message.
Q25. Does TCP automatically handle retransmission? Yes, TCP handles transport
     retransmissions; the application does not implement its own ARQ here.

====================================================================
 DRY RUN
====================================================================
HELLO: Client connects; sends HHello from Client!; half-closes sending.
Server reads H, then collects Hello from Client! until recv returns 0.
Server sends Hello from Server! and closes connected socket.
Client reads reply until EOF and displays it.

FILE: Client opens sample.txt, sends F, then sends all file bytes.
Client half-closes sending; server reads F and writes chunks until EOF.
Server closes file and sends status; client receives status.
Example partial send: size=10, first send returns 4, total becomes 4.
Second send starts at data+4 with size-total=6. If it returns 6,
total becomes 10 and sendAll returns true.
Example partial file read: a 1500-byte file is read as 1024 then 476 bytes.

LIMITATIONS OF ORIGINAL CLASSROOM PROGRAM
- Server handles one client at a time, with no receive timeout.
- Output filename is fixed and overwritten for each file transfer.
- No explicit file length or checksum is sent. Graceful EOF is the delimiter;
  an early close can leave a partial file and may look successful to server.
- Server listens on all IPv4 interfaces. Use a trusted lab network.
- No authentication, encryption or automatic file integrity verification.
- Some errors return to main and result in exit status 0.
- Windows Winsock runtime execution was not tested in this environment.
  Original executable code is preserved; these are explanatory comments.

====================================================================
 ALGORITHM (MAIN, SERVER, CLIENT AND HELPERS)
====================================================================
MAIN:
1. Start and read mode from command-line arguments.
2. Validate mode and required filename argument.
3. Initialize Winsock and create an IPv4 TCP socket.
4. Set port 5005 and address family IPv4.
5. If server, bind to all local interfaces and call server().
6. Otherwise, read optional IP and filename, convert IP, connect to server.
7. Call client() with selected mode.
8. Close socket, clean up Winsock and stop.

SERVER:
1. Bind listening socket to local address and port.
2. Listen for pending connections.
3. Accept a client and obtain connected socket.
4. Read one mode byte. If missing, close client and accept next.
5. If H, receive text until EOF and prepare Hello reply.
6. If F, receive and write file chunks until EOF and prepare status reply.
7. Otherwise prepare invalid-request response.
8. Send entire reply, close connected socket, repeat from step 3.

CLIENT:
1. Use already connected socket.
2. If hello, send H header followed by Hello text.
3. Otherwise open file, send F header and complete file bytes.
4. Half-close send direction using shutdown(SD_SEND).
5. Receive reply until EOF, display it and return to main.

SENDALL:
1. Set total sent to zero.
2. Send bytes starting at data + total, requesting size - total bytes.
3. If send fails or makes no progress, return false.
4. Add returned count to total; repeat until total equals size.
5. Return true.

RECEIVETEXT:
1. Initialize empty message; receive chunks of up to 1024 bytes.
2. Append exactly the returned number of bytes until recv returns <= 0.
3. On error return empty string; otherwise return message.

SENDFILE:
1. Open input file in binary mode; fail if unable to open.
2. Send F header using sendAll.
3. Read chunks, including last partial chunk using gcount().
4. Send each chunk using sendAll and update total.
5. Check stream errors, display total and return success/failure.

RECEIVEFILE:
1. Open received_file.txt in binary output mode.
2. Receive chunks and write exactly n bytes; update total.
3. Repeat until EOF or socket error.
4. Close file and check errors.
5. Display total and return status message.
====================================================================
*/
