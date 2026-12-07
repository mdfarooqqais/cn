/*
=======================================================================
 PRACTICAL 12 - TCP AUDIO AND VIDEO FILE TRANSFER
 Beginner-friendly commented source code for practical and viva
=======================================================================
 AIM: Transfer audio and video files using TCP sockets and analyze
      the packets using Wireshark.

 Both programs can run on the same Windows computer using 127.0.0.1.
 Receiver = TCP server; sender = TCP client.
 The first byte identifies the file type: A = audio, V = video.
 All remaining bytes are the original file contents.
 Y = application-level confirmation from the receiver.
=======================================================================
*/

#include <iostream>   // cout and endl: display messages on the console.
#include <fstream>    // ifstream and ofstream: read and write files.
#include <string>     // string: store filenames, IP addresses and modes.
#include <winsock2.h> // Windows socket types, constants and functions.
#include <ws2tcpip.h> // Additional networking functions, e.g. inet_pton.
using namespace std;  // Use standard library names without std:: prefix.

// const means the value cannot be changed after initialization.
const int PORT = 5007;   // Fixed TCP port used by sender and receiver.
const int BUFFER = 4096; // Maximum bytes processed in one file chunk.

// ====================================================================
// 1. SEND COMPLETE DATA
// ====================================================================
// Purpose: Keep calling send() until all requested bytes are sent.
// TCP send() can accept fewer bytes than requested in a single call.
// Parameters:
//   sock : connected socket (SOCKET is a Windows socket handle type).
//   data : pointer to the first byte of the data to send.
//          const char* means this function cannot modify those bytes.
//   size : total number of bytes to send, not necessarily text length.
// Return type bool: true = all bytes sent; false = sending failed.
bool sendAll(SOCKET sock, const char* data, int size) {

    int total = 0; // Number of bytes accepted by send() so far.

    while (total < size) { // Repeat while some bytes remain unsent.

        // send(socket, buffer address, number of bytes, flags).
        // sock: connected TCP socket.
        // data + total: pointer arithmetic; skip already sent bytes.
        // size - total: number of remaining bytes.
        // 0: use normal sending behavior (no special flags).
        // n: number of bytes accepted, or SOCKET_ERROR on failure.
        int n = send(sock, data + total, size - total, 0);

        if (n <= 0)       // No progress or a socket error.
            return false; // Immediately exit and report failure.

        total += n; // Same as total = total + n.
    }

    return true; // All requested bytes have been accepted by TCP.
}

// ====================================================================
// 2. SENDER FUNCTION - READ AND SEND AUDIO/VIDEO
// ====================================================================
// void: this function does not return a value.
// Parameters:
//   sock     : connected TCP socket used to send the file.
//   filename : path/name of the source file, passed by value.
//   type     : one character, 'A' for audio or 'V' for video.
void sendFile(SOCKET sock, string filename, char type) {

    // ifstream = input file stream, used to read a file.
    // filename specifies which file to open.
    // ios::binary opens it in binary mode, preserving exact bytes.
    // :: is the scope resolution operator (binary belongs to ios).
    ifstream file(filename, ios::binary);

    if (!file) { // ! means logical NOT; test whether opening failed.
        cout << "File not found\n"; // \n starts a new line.
        return; // Exit this void function; local file closes automatically.
    }

    // Send the one-byte type header before any file contents.
    // &type obtains the memory address of the variable type.
    // sendAll arguments: socket, address of type, number of bytes (1).
    if (!sendAll(sock, &type, 1)) {
        cout << "Sending failed\n";
        return;
    }

    char buffer[BUFFER]; // Temporary array holding up to 4096 raw bytes.
    long long total = 0; // Large integer to count file bytes sent.

    // file.read(buffer, BUFFER): attempt to read 4096 bytes.
    // file.gcount(): actual number of bytes read by the last read().
    // || means logical OR; it evaluates the right side only if needed.
    // The second condition ensures a final partial chunk is also sent.
    // Example: a 5000-byte file gives chunks of 4096 and 904 bytes.
    while (file.read(buffer, BUFFER) || file.gcount() > 0) {

        int n = file.gcount(); // Actual bytes read, at most BUFFER.

        // Send only the valid bytes, not the entire buffer every time.
        if (!sendAll(sock, buffer, n)) {
            cout << "File sending failed\n";
            return;
        }

        total += n; // Add this chunk's bytes to the running total.
    }

    // eof() = end-of-file flag; bad() = serious stream error flag.
    // Normal completion reaches EOF without a serious read error.
    if (!file.eof() || file.bad()) {
        cout << "File reading failed\n";
        return;
    }

    file.close(); // Close the source file and release its file handle.

    // shutdown(socket, direction): disable a communication direction.
    // SD_SEND: stop sending while still allowing incoming data.
    // TCP sends FIN after queued data, telling receiver no more bytes
    // will arrive from this sender. This acts as our end-of-file marker.
    // It does NOT close the socket completely.
    if (shutdown(sock, SD_SEND) == SOCKET_ERROR) {
        cout << "Shutdown failed\n";
        return;
    }

    cout << "Bytes sent: " << total << endl; // endl prints newline and flushes.

    char reply; // Holds the receiver's one-byte confirmation.

    // recv(socket, destination address, maximum bytes, flags).
    // &reply: address where the received byte will be stored.
    // 1: receive at most one byte; 0: normal receiving behavior.
    // == checks equality; && means AND (both conditions must be true).
    // Short-circuit AND avoids checking reply if no byte was received.
    if (recv(sock, &reply, 1, 0) == 1 && reply == 'Y')
        cout << "File transferred successfully\n";
    else
        cout << "Transfer not confirmed\n";
}

// ====================================================================
// 3. RECEIVER FUNCTION - RECEIVE AND SAVE AUDIO/VIDEO
// ====================================================================
// Parameter client: connected socket returned by accept().
// It is different from the listening socket in main().
// Return type void: no value returned; confirmation is sent via TCP.
void receiveFile(SOCKET client) {

    char type; // Stores the first byte indicating the file type.

    // Read exactly one byte at most, leaving file data in TCP's stream.
    // != means not equal. A successful read here must return 1.
    if (recv(client, &type, 1, 0) != 1) {
        cout << "Receiving failed\n";
        return;
    }

    string filename; // Destination filename chosen by the receiver.

    if (type == 'A') // Single quotes represent a single character.
        filename = "received_audio.mp3"; // Double quotes represent a string.

    else if (type == 'V')
        filename = "received_video.mp4";

    else { // Any other header is invalid for this application protocol.
        cout << "Invalid file type\n";
        return;
    }

    // ofstream = output file stream, used to write a file.
    // Binary mode prevents text-mode conversions of file bytes.
    // Existing files with the same name are normally overwritten.
    ofstream file(filename, ios::binary);

    if (!file) { // Check if the destination file could be created/opened.
        cout << "Cannot create file\n";
        return;
    }

    cout << "Receiving: " << filename << endl;

    char buffer[BUFFER]; // Temporary storage for received bytes.
    long long total = 0; // Counts file bytes written (excluding type byte).
    int n; // Number of bytes returned by recv().

    while (true) { // Repeat until sender finishes or a socket error occurs.

        // recv may return any positive number up to BUFFER.
        // TCP is a byte stream; receive chunks need not match send chunks.
        n = recv(client, buffer, BUFFER, 0);

        // n > 0: bytes received; n == 0: graceful end of stream.
        // n == SOCKET_ERROR (normally -1): receiving failed.
        if (n <= 0)
            break; // Exit the nearest loop, then check for errors below.

        // write(pointer to bytes, byte count): store exactly n raw bytes.
        // Binary files may contain zero bytes, so do not use strlen().
        file.write(buffer, n);

        if (!file) { // Check whether writing failed, e.g. disk full.
            cout << "File writing failed\n";
            return;
        }

        total += n; // Update number of bytes successfully written.
    }

    file.close(); // Flush and close the destination file.

    // A failed recv() or failed file stream indicates unsuccessful transfer.
    if (n == SOCKET_ERROR || !file) {
        cout << "File transfer failed\n";
        return;
    }

    cout << "Bytes received: " << total << endl;
    cout << "File received successfully\n";

    // Send Y as application-level confirmation after saving the file.
    // "Y" contains Y followed by a null terminator, but size 1 sends only Y.
    if (!sendAll(client, "Y", 1))
        cout << "Confirmation sending failed\n";
}

// ====================================================================
// 4. MAIN FUNCTION - COMMAND LINE AND SOCKET SETUP
// ====================================================================
// int: main returns an integer exit status to the operating system.
// argc: argument count, including the executable name.
// argv: array of pointers to command-line strings (zero-based).
// Example: .\12.exe audio audio.mp3
// argc = 3; argv[0] = executable; argv[1] = audio; argv[2] = audio.mp3.
// Optional argv[3] specifies the receiver IP address.
int main(int argc, char* argv[]) {

    if (argc < 2) { // No mode supplied; print usage instructions.
        cout << "Receiver: media.exe recv\n";
        cout << "Audio: media.exe audio audio.mp3\n";
        cout << "Video: media.exe video video.mp4\n";
        return 1; // Nonzero exit status indicates unsuccessful execution.
    }

    string mode = argv[1]; // Store the selected mode as a C++ string.

    // WSADATA: structure storing information about Windows Sockets.
    WSADATA wsa;

    // WSAStartup(version, pointer to WSADATA) initializes Winsock.
    // MAKEWORD(2, 2) requests Winsock version 2.2.
    // &wsa allows the function to fill the structure with information.
    // Return value 0 means success; other values indicate errors.
    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) {
        cout << "Winsock initialization failed\n";
        return 1;
    }

    // socket(address family, socket type, protocol).
    // AF_INET = IPv4; SOCK_STREAM = reliable byte-stream socket.
    // 0 = let Winsock choose the default protocol (TCP here).
    SOCKET sock = socket(AF_INET, SOCK_STREAM, 0);

    if (sock == INVALID_SOCKET) { // Socket creation failed.
        cout << "Socket creation failed\n";
        WSACleanup(); // Release resources initialized by WSAStartup().
        return 1;
    }

    sockaddr_in address = {}; // IPv4 socket address structure, zero-initialized.

    address.sin_family = AF_INET; // Set address family to IPv4.
    address.sin_port = htons(PORT); // Convert port to network byte order.

    // ---------------------------------------------------------------
    // RECEIVER MODE (TCP SERVER)
    // ---------------------------------------------------------------
    if (mode == "recv") {

        // INADDR_ANY = bind to all available local IPv4 interfaces.
        address.sin_addr.s_addr = INADDR_ANY;

        // bind(socket, address pointer, address size): assign local endpoint.
        // (sockaddr*)&address: cast IPv4 address pointer to the generic
        // sockaddr pointer type expected by the socket API.
        // sizeof(address): size of the address structure in bytes.
        // listen(socket, backlog): mark socket as a listening TCP socket.
        // 5 is the requested pending connection queue length, not the
        // total number of clients the server can ever serve.
        // || short-circuits, so listen is skipped if bind fails.
        if (bind(sock, (sockaddr*)&address,
                 sizeof(address)) == SOCKET_ERROR ||
            listen(sock, 5) == SOCKET_ERROR) {

            cout << "Bind or listen failed\n";
        }
        else {

            while (true) { // Accept successive clients until stopped.

                cout << "Waiting for sender...\n";

                // accept(listening socket, peer address pointer, length pointer).
                // NULL, NULL: do not request the connecting peer's address.
                // accept returns a NEW connected socket for this client.
                SOCKET client = accept(sock, NULL, NULL);

                if (client == INVALID_SOCKET) {
                    cout << "Accept failed\n";
                    break; // Stop accepting connections on error.
                }

                receiveFile(client); // Argument is the accepted socket.

                closesocket(client); // Close this connection, not the listener.
            }
        }
    }

    // ---------------------------------------------------------------
    // SENDER MODE (TCP CLIENT)
    // ---------------------------------------------------------------
    // Parentheses group the audio/video choices; argc ensures a filename.
    else if ((mode == "audio" || mode == "video") &&
             argc >= 3) {

        string ip = "127.0.0.1"; // Default loopback IP for the same PC.

        if (argc >= 4) // If an optional destination IP is provided...
            ip = argv[3]; // ...use it instead of loopback.

        // inet_pton(family, text IP, destination address pointer).
        // ip.c_str(): pointer to the null-terminated characters of ip.
        // &address.sin_addr: location for the converted binary IPv4 address.
        // Return 1 = valid conversion, 0 = invalid text, -1 = error.
        if (inet_pton(AF_INET, ip.c_str(),
                      &address.sin_addr) != 1) {

            cout << "Invalid IP address\n";
        }
        // connect(socket, remote address pointer, address size).
        // Establish a TCP connection using the destination IP and port.
        // TCP performs the three-way handshake internally.
        else if (connect(sock, (sockaddr*)&address,
                         sizeof(address)) == SOCKET_ERROR) {

            cout << "Connection failed\n";
        }
        else {

            cout << "Connected to receiver\n";

            // Arguments: connected socket, filename, one-byte file type.
            if (mode == "audio")
                sendFile(sock, argv[2], 'A');
            else
                sendFile(sock, argv[2], 'V');
        }
    }
    else { // Neither receiver mode nor a valid sender command.

        cout << "Invalid command\n";
    }

    closesocket(sock); // Release main socket: listener or sender connection.
    WSACleanup(); // Finish using the Windows socket library.

    return 0; // Normal end of main (original code also returns 0 for some errors).
}

/*
=======================================================================
 QUICK VIVA REVISION
=======================================================================
 1. What is TCP? Transmission Control Protocol: connection-oriented,
    reliable, ordered byte-stream transport.
 2. Why use TCP here? File contents must arrive in order without missing
    bytes. TCP handles transport-level loss recovery internally.
 3. What is a socket? An endpoint used by an application for communication.
 4. Why use port 5007? It identifies this application's TCP service.
 5. What is 127.0.0.1? Loopback address for communicating on the same PC.
 6. Why use binary mode? To preserve all bytes of MP3 and MP4 files.
 7. Why use a buffer? To process the file in small chunks rather than
    loading the complete file into memory.
 8. Why 4096? A convenient chunk size; it is not a TCP packet size.
 9. Why sendAll()? A send() call can accept fewer bytes than requested.
10. What is partial sending? Some requested bytes are accepted, so the
    remaining bytes must be sent in later calls.
11. Why gcount()? The final file chunk may be smaller than 4096 bytes.
12. Why send A or V first? TCP does not know the file type; the program
    uses its own one-byte application header to select the output name.
13. Why use shutdown(SD_SEND)? To signal end of the byte stream while
    still receiving the confirmation Y.
14. What does recv return? Positive byte count, 0 for graceful closure,
    or SOCKET_ERROR on failure.
15. What is Y? An application-level confirmation, not a TCP ACK packet.
16. What is TCP ACK? A transport-level acknowledgment of received bytes.
17. What is the three-way handshake? SYN, SYN-ACK, ACK.
18. Why use accept()? To obtain a separate connected socket for a client.
19. Difference between bind and connect? bind sets the local endpoint;
    connect establishes a connection to a remote endpoint.
20. Difference between shutdown and closesocket? shutdown disables one
    or both directions; closesocket releases the socket handle.
21. What does htons do? Converts a 16-bit value to network byte order.
22. What does inet_pton do? Converts an IP address string to binary form.
23. Why long long? To count large files without overflowing a typical int.
24. Why compare hashes? Matching hashes provide strong evidence that the
    source and received files contain identical bytes.
25. Is this live streaming? No. It transfers complete stored media files.

=======================================================================
 DRY RUN - AUDIO FILE OF 5000 BYTES (IDEALIZED)
=======================================================================
 Command: .\12.exe audio audio.mp3
 argc = 3; mode = audio; filename = audio.mp3; ip = 127.0.0.1.
 1. Sender connects to receiver on port 5007.
 2. Sender sends A (1-byte header).
 3. Sender reads and sends 4096 file bytes. total = 4096.
 4. Sender reads and sends remaining 904 bytes. total = 5000.
 5. Sender calls shutdown(SD_SEND).
 6. Receiver reads A and creates received_audio.mp3.
 7. Receiver reads file data in chunks until recv returns 0.
    Actual receive chunk boundaries can differ from sender chunks.
 8. Receiver closes file, prints Bytes received: 5000, and sends Y.
 9. Sender receives Y and prints File transferred successfully.
10. Both sides close the connected sockets; receiver keeps listening.

 LIMITATIONS OF THIS CLASSROOM PROGRAM (original logic retained):
 - No explicit expected file size or application checksum is transmitted.
   Y confirms saving through the observed end of stream, not independent
   verification of the complete original file. Compare hashes separately.
 - A premature orderly close can look like the end of a complete file.
 - No socket timeout is configured, so a stalled peer can cause waiting.
 - Receiver serves one client at a time and overwrites fixed output names.
 - File types are identified by the selected mode, not validated contents.
 - INADDR_ANY exposes the listener on all local IPv4 interfaces; use a
   trusted lab network and appropriate firewall settings.
 - Usage messages say media.exe; the practical compiles as 12.exe.

=======================================================================
 PRACTICAL EXECUTION AND WIRESHARK
=======================================================================
 1. Copy audio.mp3 and video.mp4 into the practical folder.
 2. Open PowerShell:
    cd D:\cn_exam_practical\10_th
 3. Compile:
    g++ -std=c++14 12.cpp -o 12.exe -lws2_32
    -std=c++14 selects C++14; -o specifies executable name;
    -lws2_32 links the Windows socket library.
 4. Open Wireshark, select Adapter for loopback traffic capture,
    start capture and apply display filter: tcp.port == 5007
 5. Terminal 1 (Receiver):
    .\12.exe recv
 6. Terminal 2 (Sender), in the same practical folder:
    .\12.exe audio audio.mp3
    .\12.exe video video.mp4
    Optional IP example: .\12.exe audio audio.mp3 127.0.0.1
 7. Play received_audio.mp3 and received_video.mp4.
 8. Verify file integrity using PowerShell:
    Get-FileHash audio.mp3
    Get-FileHash received_audio.mp3
    Get-FileHash video.mp4
    Get-FileHash received_video.mp4
    Compare original and received hashes for each file.
 9. Observe TCP handshake, data, ACK and connection termination.
    Right-click packet -> Follow -> TCP Stream; select Hex Dump.
    The first application byte is A (hex 41) or V (hex 56).
    The confirmation Y is hex 59 in the reverse direction.
10. Stop capture and save as multimedia_capture.pcapng.
11. Stop receiver using Ctrl+C.

 Result (after successful practical execution): Audio and video files
 are transferred using TCP and packets are analyzed using Wireshark.

=======================================================================
 ALGORITHMS (AT THE END OF THE PROGRAM)
=======================================================================

 ALGORITHM 1: MAIN FUNCTION
 1. Start.
 2. Read command-line arguments and determine mode.
 3. Initialize Winsock version 2.2.
 4. Create IPv4 TCP socket and set port 5007.
 5. If mode is recv:
    a. Set address to INADDR_ANY and bind the socket.
    b. Listen for connections.
    c. Accept a connection, call receiveFile, and close client socket.
    d. Repeat step c until stopped or accept fails.
 6. Otherwise, if mode is audio or video and filename is provided:
    a. Set default IP 127.0.0.1 or use optional IP argument.
    b. Convert IP and connect to receiver.
    c. Call sendFile with filename and type A or V.
 7. Otherwise display invalid command.
 8. Close main socket and clean up Winsock.
 9. Stop.

 ALGORITHM 2: sendAll
 1. Set total = 0.
 2. While total is less than size:
    a. Send bytes beginning at data + total, length size - total.
    b. If sending fails or makes no progress, return false.
    c. Add number of bytes sent to total.
 3. Return true.

 ALGORITHM 3: SENDER (sendFile)
 1. Open source file in binary read mode.
 2. If opening fails, report error and return.
 3. Send file type A or V using sendAll.
 4. Initialize byte counter to zero.
 5. Read file chunks of up to 4096 bytes, including final partial chunk.
 6. Send each chunk completely and update byte counter.
 7. Check file reading errors and close file.
 8. Call shutdown with SD_SEND to indicate end of file.
 9. Display number of bytes sent.
10. Receive one-byte confirmation.
11. If confirmation is Y, display success; otherwise report unconfirmed.
12. Return to main.

 ALGORITHM 4: RECEIVER (receiveFile)
 1. Receive one-byte file type from connected sender.
 2. Choose received_audio.mp3 for A or received_video.mp4 for V.
    If invalid, report error and return.
 3. Open destination file in binary write mode.
 4. Initialize byte counter to zero.
 5. Receive up to 4096 bytes at a time.
 6. For each positive byte count, write exactly those bytes and update total.
 7. Repeat until recv returns zero or an error.
 8. Close file and check receiving/writing errors.
 9. Display number of bytes received and success message if no error.
10. Send confirmation Y using sendAll.
11. Return to main.
=======================================================================
*/
