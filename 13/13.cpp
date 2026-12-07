/* PRACTICAL 13 - UDP FILE TRANSFER AND WIRESHARK
   Aim: Transfer script, text, audio and video files using UDP.
   UDP does not guarantee delivery or order. This program adds a simple
   stop-and-wait mechanism: send one packet, wait for its ACK, retry if needed.
   Both programs can run on one Windows PC using loopback (127.0.0.1).
   Packet format: command + space + sequence number + newline + payload.
   START identifies file type; DATA carries bytes; END marks completion.
*/
#include <iostream> // cout, endl: console output
#include <fstream>  // ifstream (read files), ofstream (write files)
#include <string>   // string, to_string, append, substr, find
#include <sstream>  // stringstream: read fields from a string
#include <winsock2.h> // Windows socket types and networking functions
#include <ws2tcpip.h> // IP address conversion functions, including inet_pton
using namespace std; // Use standard names without the std:: prefix.

const int PORT = 5008; // const: value cannot be changed; destination UDP port.
const int BUFFER = 1024; // Maximum file payload per DATA packet, in bytes.

// ---------------- SELECT OUTPUT FILENAME ----------------
// Parameter: type = file category received from sender (passed by value).
// Return type string: output filename, or empty string for invalid type.
string getFilename(string type) {

    if (type == "script") // == compares strings; it does not assign.
        return "recv_script.py"; // return immediately exits the function.

    if (type == "text")
        return "recv_sample.txt";

    if (type == "audio")
        return "recv_audio.mp3";

    if (type == "video")
        return "recv_video.mp4";

    return ""; // No supported type matched.
}

// ---------------- SEND ONE PACKET AND WAIT FOR ACK ----------------
// bool: returns true for success or false for failure.
// sock: connected UDP socket handle; packet: complete datagram bytes;
// seq: sequence number for which the sender expects an ACK.
// Arguments are the actual values supplied when calling this function.
bool sendPacket(SOCKET sock, string packet, int seq) {

    char buffer[100]; // Array for receiving a short acknowledgment.
    string ack = "ACK " + to_string(seq); // Convert integer seq to text.

    // i begins at 0; i < 3 allows 3 total attempts; i++ increments i.
    for (int i = 0; i < 3; i++) {

        // send(socket, pointer to bytes, byte count, flags).
        // c_str() returns a pointer to the string's character array.
        // size() counts bytes, including embedded zero bytes if present.
        // Flags 0 means normal operation. UDP sends one datagram here.
        int n = send(sock, packet.c_str(),
                     packet.size(), 0);

        if (n == SOCKET_ERROR) { // Winsock uses SOCKET_ERROR (-1) on failure.
            cout << "Sending failed\n"; // \n inserts a newline.
            return false;
        }

        // recv(socket, destination buffer, maximum bytes, flags).
        // sizeof(buffer) gives its capacity (100 bytes). n is bytes received
        // or SOCKET_ERROR. SO_RCVTIMEO in main limits the waiting time.
        n = recv(sock, buffer, sizeof(buffer), 0);

        // && means both conditions must be true (short-circuit evaluation).
        // string(buffer, n) copies exactly n bytes, not up to a null byte.
        // Only an ACK matching this packet's sequence number is accepted.
        if (n > 0 && string(buffer, n) == ack)
            return true;

        cout << "Retrying packet " << seq << endl; // Missing/wrong ACK.
    }

    return false; // All three attempts failed.
}

// ---------------- SENDER ----------------
// void: no return value. sock: UDP socket; type: category; filename: path.
void sendFile(SOCKET sock, string type, string filename) {

    // ifstream opens an input file; ios::binary prevents text conversions.
    ifstream file(filename, ios::binary);

    if (!file) { // ! means NOT; checks whether opening the file failed.
        cout << "File not found\n";
        return; // Exit this void function without returning a value.
    }

    // START has sequence 0 and file type as payload after the newline.
    // Example arguments: sock, "START 0\ntext", 0.
    if (!sendPacket(sock, "START 0\n" + type, 0)) {
        cout << "Transfer failed\n";
        return;
    }

    char buffer[BUFFER]; // Temporary storage for up to 1024 file bytes.
    int seq = 1; // DATA packets begin with sequence 1; START used 0.
    long long total = 0; // Large integer for total payload bytes sent.

    // read(pointer, maximum bytes) attempts to read BUFFER bytes.
    // || means OR. gcount() returns actual bytes read by the last read().
    // The OR condition processes a final partial chunk even at EOF.
    while (file.read(buffer, BUFFER) || file.gcount() > 0) {

        int n = file.gcount(); // Actual bytes in this chunk, 1 to 1024.

        string packet = "DATA " + to_string(seq) + "\n"; // Text header.

        // append(pointer, count) adds exactly n bytes, including '\0'.
        // This is essential for audio/video; never assume binary is C text.
        packet.append(buffer, n);

        // Stop-and-wait: do not advance until this packet is acknowledged.
        if (!sendPacket(sock, packet, seq)) {
            cout << "Transfer failed\n";
            return;
        }

        cout << "Packet " << seq << " acknowledged\n";

        total += n; // Same as total = total + n; count payload, not header.
        seq++; // Next packet gets the next integer sequence number.
    }

    if (!file.eof()) { // eof() checks whether end-of-file was reached.
        cout << "File reading failed\n";
        return;
    }

    // END has the next sequence number and an empty payload.
    // UDP has no TCP-style end-of-stream indication, so END is explicit.
    if (!sendPacket(sock, "END " + to_string(seq) + "\n", seq)) {
        cout << "Transfer failed\n";
        return;
    }

    file.close(); // Close the input file and release its resources.

    cout << "Bytes sent: " << total << endl; // Excludes headers and retries.
    cout << "File transferred successfully\n";
}

// ---------------- RECEIVER ----------------
// sock is the local UDP socket already bound to port 5008 by main().
void receiveFile(SOCKET sock) {

    ofstream file; // Output file stream; no file is open yet.

    char buffer[2048]; // Holds header plus up to 1024 bytes of payload.

    sockaddr_in sender = {}; // IPv4 source address of current datagram.
    sockaddr_in peer = {}; // Address of sender of the active transfer.
    // {} zero-initializes the structure members.

    int expected = 0; // Expected sequence number (START = 0).
    long long total = 0; // Total file payload bytes written.

    cout << "Waiting for file...\n";

    while (true) { // Infinite loop: receive multiple files until stopped.

        int len = sizeof(sender); // Address structure size in bytes.

        // recvfrom(socket, buffer, capacity, flags, source address, address length).
        // (sockaddr*)&sender casts the IPv4 structure pointer to generic sockaddr*.
        // & gives the variable's address so Winsock can fill sender and len.
        int n = recvfrom(sock, buffer, sizeof(buffer),
                         0, (sockaddr*)&sender, &len);

        if (n == SOCKET_ERROR) {
            cout << "Receiving failed\n";
            continue; // Skip remaining statements and wait for another packet.
        }

        string packet(buffer, n); // Copy the whole datagram, including binary bytes.

        int pos = packet.find('\n'); // Locate first newline separating header/data.
        // find() actually returns string::size_type; not found is string::npos.
        // This original code stores it in int and tests -1 (usual Windows result).
        if (pos == -1)
            continue; // Missing delimiter: ignore malformed packet.

        string header = packet.substr(0, pos); // substr(start, count).
        string data = packet.substr(pos + 1); // From after newline to end.
        // Any later newlines in binary payload remain untouched.

        stringstream ss(header); // Treat header text like an input stream.

        string command; // START, DATA or END.
        int seq; // Sequence number extracted from header.

        // >> extracts whitespace-separated values and parses seq as integer.
        // If either extraction fails, ! converts the failed stream to true.
        if (!(ss >> command >> seq))
            continue;

        // Start a new transfer only when no output file is currently open.
        if (command == "START" && seq == 0 &&
            !file.is_open()) {

            string filename = getFilename(data); // START payload is file category.

            if (filename.empty()) // empty() is true for a zero-length string.
                continue; // Unsupported type; no ACK.

            file.clear(); // Reset stream error/state flags before reusing it.
            file.open(filename, ios::binary); // Open output (overwrites existing file).

            if (!file) {
                cout << "Cannot create file\n";
                continue;
            }

            peer = sender; // Remember source IP and UDP port of this transfer.
            expected = 0; // Reset sequence state for the new file.
            total = 0; // Reset byte count.

            cout << "Receiving: " << filename << endl;
        }

        // Reject packets from any source other than the active sender.
        // sin_port is network-order port; sin_addr.s_addr is IPv4 address.
        // != means not equal; either difference causes rejection.
        if (sender.sin_port != peer.sin_port ||
            sender.sin_addr.s_addr != peer.sin_addr.s_addr)
            continue;

        // Only the expected sequence is processed as new data.
        if (seq == expected) {

            if (command == "DATA" && file.is_open()) {

                // data.data() points to payload bytes; size() gives byte count.
                // write(pointer, count) writes raw bytes, including zero bytes.
                file.write(data.data(), data.size());

                if (!file) { // Check stream state after writing.
                    cout << "File writing failed\n";
                    return;
                }

                total += data.size(); // Count newly written file bytes only.

                cout << "Packet " << seq << " received\n";
            }
            else if (command == "END" && file.is_open()) {

                file.close(); // Flush and close output file.

                if (!file) { // Check whether saving/closing failed.
                    cout << "File saving failed\n";
                    return;
                }

                cout << "Bytes received: " << total << endl;
                cout << "File received successfully\n";
                cout << "Waiting for next file...\n";
            }
            // START 0 with open file is allowed to fall through to ACK.
            // Other unsupported command/state combinations are ignored.
            else if (command != "START" || seq != 0 ||
                     !file.is_open()) {

                continue;
            }

            expected++; // Next sequence expected after successful processing.
        }
        // If it is exactly the previous sequence, it may be a retransmission
        // caused by lost ACK. Do not write it again; send its ACK again.
        // All other unexpected sequence numbers are ignored.
        else if (seq != expected - 1) {

            continue;
        }

        string ack = "ACK " + to_string(seq); // Example: ACK 2.

        // sendto(socket, data pointer, byte count, flags, destination, length).
        // Receiver is unconnected, so it specifies sender as destination.
        // Original code does not check sendto() return value here.
        sendto(sock, ack.c_str(), ack.size(), 0,
               (sockaddr*)&sender, len);
    }
}

// ---------------- MAIN ----------------
// argc = number of command-line arguments (including executable name).
// argv = array of C-string pointers containing those arguments.
// Example: .\13.exe send text sample.txt
// argc=4; argv[0]=executable, argv[1]=send, argv[2]=text, argv[3]=sample.txt.
// int return: 0 usually means normal exit; nonzero indicates failure.
int main(int argc, char* argv[]) {

    if (argc < 2) { // No mode supplied; show usage and exit.
        cout << "Receiver: udp.exe recv\n";
        cout << "Sender: udp.exe send type filename\n";
        return 1;
    }

    string mode = argv[1]; // Convert first user argument to C++ string.

    WSADATA wsa; // Structure for Winsock initialization information.

    // WSAStartup(version, output structure pointer) initializes networking.
    // MAKEWORD(2, 2) requests Winsock version 2.2; &wsa gives its address.
    // Return value 0 means success.
    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) {
        cout << "Winsock initialization failed\n";
        return 1;
    }

    // socket(address family, socket type, protocol).
    // AF_INET = IPv4; SOCK_DGRAM = datagram (UDP); 0 = default protocol.
    // SOCKET is a Windows socket handle type, not a port number.
    SOCKET sock = socket(AF_INET, SOCK_DGRAM, 0);

    if (sock == INVALID_SOCKET) { // Socket creation failed.
        cout << "Socket creation failed\n";
        WSACleanup(); // Release Winsock resources after successful startup.
        return 1;
    }

    sockaddr_in address = {}; // IPv4 address structure, initialized to zero.

    address.sin_family = AF_INET; // IPv4 address family.
    address.sin_port = htons(PORT); // Host-to-network short: port byte order.

    // Receiver mode: bind local socket, then receive datagrams.
    if (mode == "recv") {

        address.sin_addr.s_addr = INADDR_ANY; // Accept on all local IPv4 interfaces.

        // bind(socket, local address pointer, address structure size).
        // Assigns UDP port 5008 to the local socket.
        if (bind(sock, (sockaddr*)&address,
                 sizeof(address)) == SOCKET_ERROR) {

            cout << "Bind failed\n";
        }
        else {

            receiveFile(sock); // Argument is the successfully bound socket.
        }
    }

    // Sender requires type and filename as well as mode.
    else if (mode == "send" && argc >= 4) {

        string type = argv[2]; // File category, e.g. audio.
        string filename = argv[3]; // Input file path, e.g. audio.mp3.

        string ip = "127.0.0.1"; // Default destination: same PC (loopback).

        if (argc >= 5)
            ip = argv[4]; // Optional remote IPv4 address.

        DWORD timeout = 2000; // Windows unsigned 32-bit integer; milliseconds.

        if (getFilename(type).empty()) { // Reject unsupported file category.

            cout << "Invalid file type\n";
        }
        // inet_pton(family, text IP pointer, destination binary address pointer).
        // Returns 1 for valid conversion, 0 for invalid address, -1 for error.
        else if (inet_pton(AF_INET, ip.c_str(),
                           &address.sin_addr) != 1) {

            cout << "Invalid IP address\n";
        }
        // setsockopt(socket, level, option, value pointer, value size).
        // SOL_SOCKET = socket-level option; SO_RCVTIMEO = receive wait limit.
        // (char*)&timeout casts the value address to the required pointer type.
        else if (setsockopt(sock, SOL_SOCKET, SO_RCVTIMEO,
                           (char*)&timeout, sizeof(timeout))
                           == SOCKET_ERROR) {

            cout << "Timeout setup failed\n";
        }
        // UDP connect sets a default remote IP/port for send() and recv().
        // It does NOT establish a TCP connection or perform a handshake.
        else if (connect(sock, (sockaddr*)&address,
                         sizeof(address)) == SOCKET_ERROR) {

            cout << "Socket setup failed\n";
        }
        else {

            sendFile(sock, type, filename); // Pass socket, category and path.
        }
    }
    else {

        cout << "Invalid command\n";
    }

    closesocket(sock); // Release Windows socket handle.
    WSACleanup(); // Finish Winsock usage.

    return 0; // Normal end of main (some error paths also reach here).
}

/*
================ PRACTICAL EXECUTION ================
1. Open PowerShell:
   cd D:\cn_exam_practical\11_th
2. Compile:
   g++ -std=c++14 13.cpp -o 13.exe -lws2_32
   -std=c++14 selects C++14; -o names executable; -lws2_32 links Winsock.
3. Create sample files:
   'print("Hello World")' | Set-Content script.py
   "Hello, UDP file transfer." | Set-Content sample.txt
   Copy audio.mp3 and video.mp4 into the practical folder.
4. Start Wireshark on Adapter for loopback traffic capture.
   Display filter: udp.port == 5008
5. Terminal 1: .\13.exe recv
6. Terminal 2 (same folder):
   .\13.exe send script script.py
   .\13.exe send text sample.txt
   .\13.exe send audio audio.mp3
   .\13.exe send video video.mp4
7. Compare hashes (expected True if files match):
   (Get-FileHash script.py).Hash -eq (Get-FileHash recv_script.py).Hash
   (Get-FileHash sample.txt).Hash -eq (Get-FileHash recv_sample.txt).Hash
   (Get-FileHash audio.mp3).Hash -eq (Get-FileHash recv_audio.mp3).Hash
   (Get-FileHash video.mp4).Hash -eq (Get-FileHash recv_video.mp4).Hash
8. Observe START, DATA, ACK, END in Wireshark; Follow -> UDP Stream.
9. Stop capture and save udp_file_capture.pcapng.
10. Stop receiver with Ctrl+C. Restart receiver if transfer fails.

================ DRY RUN ================
Example: text file with exactly 2500 bytes.
 Sender                              Receiver
 START 0\ntext --------------------> Open recv_sample.txt
               <-------------------- ACK 0 (expected becomes 1)
 DATA 1\n + 1024 bytes ------------> Write 1024 bytes
               <-------------------- ACK 1
 DATA 2\n + 1024 bytes ------------> Write 1024 bytes
               <-------------------- ACK 2 (suppose lost)
 Wait up to 2000 ms; resend DATA 2 -> Duplicate: do NOT write again
               <-------------------- ACK 2 again
 DATA 3\n + 452 bytes -------------> Write remaining 452 bytes
               <-------------------- ACK 3
 END 4\n --------------------------> Close file
               <-------------------- ACK 4
 Total = 1024 + 1024 + 452 = 2500 file bytes.
 START, END and headers are excluded from total.
 Packet loss is not explicitly simulated by this code.

================ QUICK VIVA QUESTIONS ================
1. What is UDP? User Datagram Protocol, a connectionless transport protocol.
2. Is UDP reliable? Not by itself; no delivery, ordering or retry guarantee.
3. What method adds reliability here? Stop-and-wait ACK and retransmission.
4. What is a datagram? One UDP message, whose boundary is preserved.
5. Why START? Tells the receiver the file category and begins a transfer.
6. Why END? Explicitly marks completion; UDP has no stream EOF.
7. Why sequence numbers? Identify packets and recognize duplicates.
8. What if an ACK is lost? Sender retries; receiver re-ACKs previous seq.
9. What is expected? The next sequence number the receiver wants.
10. Why compare sender IP and port? Keep other sources out of active transfer.
11. What does connect do for UDP? Sets default peer; no handshake.
12. Why sendto at receiver? It specifies the destination for each ACK.
13. Why recvfrom? Obtains both datagram and its source IP/port.
14. Why binary mode? Preserve all file bytes without text conversion.
15. Why append(buffer,n)? Preserve embedded null bytes and exact chunk size.
16. Why 2048 receive buffer? Room for 1024-byte payload plus text header.
17. Is BUFFER the entire UDP packet size? No, header is added to payload.
18. Why stringstream? Parse command and integer sequence from text header.
19. Why first newline only? Binary payload can contain additional newlines.
20. What is timeout? Up to 2000 ms per sender recv call.
21. How many attempts? Three total per packet (initial plus up to two retries).
22. Why file.clear()? Reset state flags before reopening the output stream.
23. What does Get-FileHash do? Computes hash to compare file contents externally.
24. Does the program transmit a file hash? No; verification is manual.
25. TCP vs UDP file transfer? TCP handles ordered reliable stream internally;
    UDP requires application-level sequencing and recovery, as in this demo.
26. What is loopback? 127.0.0.1 refers to the local computer.
27. What is htons? Converts a 16-bit value to network byte order.
28. Does the program support live streaming? No, it transfers stored files.

================ LIMITATIONS OF ORIGINAL CODE ================
- Classroom stop-and-wait demo, not a production reliable file protocol.
- No session ID, transmitted file length or end-to-end hash. Delayed old
  datagrams or interruptions may confuse state; partial files can remain.
- Receiver has no inactivity timeout. A failed transfer may leave it waiting
  with an open file; restart before retrying if needed.
- Existing output files of the same type are overwritten.
- Receiver ignores sendto errors; sender retries all nonmatching responses.
- Sender checks eof but not bad explicitly; robust code would check both.
- find() returns string::npos, not int -1; original conversion is retained.
  Portable code uses auto pos and compares to string::npos.
- Sender identity check is not authentication; receiver binds all interfaces.
- No Windows execution test was performed in the preparation environment.
- Original executable logic is retained; only comments/formatting added.

================ ALGORITHMS (END OF FILE) ================
A. MAIN ALGORITHM
1. Start and read command-line arguments.
2. If mode missing, print usage and stop.
3. Initialize Winsock 2.2 and create IPv4 UDP socket.
4. Set port 5008 in network byte order.
5. If receiver mode, bind socket to local address and call receiveFile.
6. Otherwise if valid sender mode, read type, path and optional IP.
7. Validate type and IP; set receive timeout to 2000 ms.
8. Set default UDP peer using connect and call sendFile.
9. Close socket, clean up Winsock and stop.

B. GET FILENAME ALGORITHM
1. Read file category.
2. Match script, text, audio or video to its output filename.
3. Return matched name; otherwise return empty string.

C. SEND PACKET ALGORITHM
1. Construct expected ACK string using sequence number.
2. Repeat at most three times: send complete UDP datagram.
3. If send fails, return false.
4. Receive ACK with timeout. If it matches, return true.
5. Otherwise retry. If all attempts fail, return false.

D. SEND FILE ALGORITHM
1. Open input file in binary mode; stop if opening fails.
2. Send START 0 with file category and wait for ACK 0.
3. Set sequence to 1 and total bytes to 0.
4. Read up to 1024 bytes, including final partial chunk.
5. Create DATA header, append exact bytes and send using sendPacket.
6. If ACK succeeds, add bytes to total, increment sequence and repeat.
7. If sending or reading fails, stop.
8. At EOF send END with next sequence and wait for ACK.
9. Close file and display bytes sent and success.

E. RECEIVE FILE ALGORITHM
1. Initialize output stream, sender/peer addresses, expected=0 and total=0.
2. Receive datagram using recvfrom; ignore receive errors or malformed packets.
3. Split at first newline; parse command and sequence using stringstream.
4. For START 0 when no file open, choose filename, open binary output,
   save peer address and reset expected and total.
5. Reject packet if source IP/port does not match current peer.
6. If sequence equals expected:
   a. DATA: write payload and add byte count.
   b. END: close file and report success.
   c. START: accept initialized transfer; reject invalid command/state.
   d. Increment expected after successful processing.
7. If sequence equals expected-1, do not write duplicate data.
8. Ignore other unexpected sequence numbers.
9. Send ACK for accepted or duplicate packet and repeat from step 2.

Result: Script, text, audio and video file transfer using UDP with
application-level acknowledgment and retry is demonstrated.
*/
