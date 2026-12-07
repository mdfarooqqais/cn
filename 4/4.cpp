/*
 PRACTICAL 4 - CRC (Cyclic Redundancy Check) AND WIRESHARK
 Goal: Detect corrupted binary data using CRC and resend on NACK.
 Two terminals on one Windows PC communicate using UDP.
 CRC detects errors; retransmission supplies a fresh copy of the data.
*/

#include <iostream>  // cout, endl: display output
#include <string>    // string and its member functions
#include <cstdlib>   // atoi(): convert text to integer
#include <winsock2.h> // Windows socket types and networking functions
#include <ws2tcpip.h> // Additional Windows TCP/IP declarations
using namespace std; // Use string, cout, etc. without std:: prefix

const int PORT = 5001; // const: value cannot change during execution

string generator = "1011"; // 4-bit divisor, polynomial x^3 + x + 1

// =============================================================
// 1. CRC DIVISION USING XOR
// =============================================================
// Parameter: data = binary string to divide (passed by value, so
// changes inside this function do not modify the caller's string).
// Return: string containing the last three bits (CRC remainder).
// XOR rule: equal bits give 0; different bits give 1.
// 0 XOR 0 = 0, 1 XOR 1 = 0, 0 XOR 1 = 1, 1 XOR 0 = 1.
string divideCRC(string data) {

    // size() returns the number of characters. (int) casts it to int.
    // Stop at size - 4 because the divisor occupies four positions.
    // i++ increases i by one after each iteration.
    for (int i = 0; i <= (int)data.size() - 4; i++) {

        // Divide only if the current leading bit is 1.
        // If it is 0, skip to the next position.
        if (data[i] == '1') {

            // j selects each of the four bits of the generator.
            for (int j = 0; j < 4; j++) {

                // i+j selects the matching bit of the data.
                // == compares values; = assigns a value.
                // Equal bits produce 0 (XOR).
                if (data[i + j] == generator[j])
                    data[i + j] = '0';
                else
                    data[i + j] = '1'; // Different bits produce 1.
            }
        }
    }

    // substr(start) returns all characters from start to the end.
    // A 4-bit generator has a 3-bit remainder (degree 3).
    return data.substr(data.size() - 3);
}

// =============================================================
// 2. RECEIVER FUNCTION
// =============================================================
// void: this function does not return a value.
// sock: UDP socket handle created in main().
// address: structure containing local IP, port and address family.
void receiver(SOCKET sock, sockaddr_in address) {

    // bind(socket, address pointer, address size) assigns the local
    // IP address and port to the socket so it can receive packets.
    // &address obtains the memory address of the structure.
    // (sockaddr*) casts the pointer to the generic socket address type.
    // sizeof(address) gives the structure size in bytes.
    // SOCKET_ERROR is the Winsock failure constant (-1).
    if (bind(sock, (sockaddr*)&address,
             sizeof(address)) == SOCKET_ERROR) {

        cout << "Bind failed\n"; // \n inserts a new line.
        return; // Leave this void function immediately.
    }

    cout << "Receiver waiting...\n";

    while (true) { // Repeat continuously until an error or Ctrl+C.

        char buffer[1024]; // Temporary storage for incoming bytes.

        sockaddr_in sender = {}; // Zero-initialize sender's address.
        int len = sizeof(sender); // Available address storage size.

        // recvfrom(socket, buffer, capacity, flags, source, source length)
        // sock: socket to receive from; buffer: destination memory.
        // sizeof(buffer): maximum bytes accepted; 0: default flags.
        // &sender: receives the source IP address and port.
        // &len: pointer to address length (input/output parameter).
        // Return value n is the number of bytes received, or -1 on error.
        int n = recvfrom(sock, buffer, sizeof(buffer),
                         0, (sockaddr*)&sender, &len);

        if (n == SOCKET_ERROR) {
            cout << "Receiving failed\n";
            break; // Exit the nearest loop.
        }

        // Construct a string from exactly n bytes; no null terminator needed.
        string data(buffer, n);
        string reply; // Will contain ACK or NACK.

        cout << "\nReceived Codeword: " << data << endl;
        // << sends values to cout; endl adds newline and flushes output.

        // && means logical AND: all conditions must be true.
        // Short-circuit evaluation stops at the first false condition.
        // find_first_not_of("01") finds a character other than 0 or 1.
        // string::npos means no such character was found.
        // :: is the scope resolution operator.
        // divideCRC(data) must produce a zero remainder for acceptance.
        if (data.size() >= 4 &&
            data.find_first_not_of("01") == string::npos &&
            divideCRC(data) == "000") {

            cout << "No error detected\n"; // Not proof of zero corruption.

            // substr(start, count): extract data without the last 3 CRC bits.
            cout << "Original Data: "
                 << data.substr(0, data.size() - 3) << endl;

            reply = "ACK"; // Positive acknowledgement: accepted.
        }
        else {

            cout << "Error detected\n";

            reply = "NACK"; // Negative acknowledgement: rejected.
        }

        // sendto(socket, message pointer, byte count, flags, destination,
        //        destination address length) sends a UDP datagram.
        // c_str() gives a pointer to the string's character data.
        // size() gives bytes to send (does not include the ending '\0').
        // sender contains the actual source address from recvfrom().
        // Reply to that source, including its temporary UDP port.
        if (sendto(sock, reply.c_str(), reply.size(), 0,
                   (sockaddr*)&sender, len) == SOCKET_ERROR) {

            cout << "Response sending failed\n";
        }
        else {
            cout << "Sent: " << reply << endl;
        }
    }
}

// =============================================================
// 3. SENDER FUNCTION
// =============================================================
// sock: UDP socket already connected to the receiver's address.
// data: original binary message, e.g. "1011001".
// error: 1-based bit position to flip; 0 means no simulated error.
void sender(SOCKET sock, string data, int error) {

    // Append three zeros (generator length minus one) before division.
    // + joins strings; divideCRC() returns the three-bit remainder.
    string remainder = divideCRC(data + "000");

    string original = data + remainder; // Valid codeword.
    string transmitted = original; // Separate copy to simulate corruption.

    cout << "Original Data: " << data << endl;
    cout << "Generator: " << generator << endl;
    cout << "CRC Remainder: " << remainder << endl;
    cout << "Codeword: " << original << endl;

    if (error > 0) { // Introduce error only if requested.

        // User positions begin at 1; C++ string indexes begin at 0.
        // error-1 converts a bit position into its string index.
        // Flip 0 to 1 or 1 to 0, leaving original unchanged.
        if (transmitted[error - 1] == '0')
            transmitted[error - 1] = '1';
        else
            transmitted[error - 1] = '0';

        cout << "Error introduced at bit: "
             << error << endl;
    }

    // Maximum three total attempts (initial send plus up to two retries).
    for (int attempt = 1; attempt <= 3; attempt++) {

        cout << "\nSending: " << transmitted << endl;

        // send(socket, buffer pointer, byte count, flags).
        // No destination argument is needed because connect() already
        // specified the receiver. This is still UDP, not TCP.
        if (send(sock, transmitted.c_str(),
                 transmitted.size(), 0) == SOCKET_ERROR) {

            cout << "Sending failed\n";
            return; // End sender function on send failure.
        }

        char buffer[100]; // Storage for ACK/NACK response.

        // recv(socket, buffer, capacity, flags): receive from connected peer.
        // The receive timeout configured in main() limits the wait.
        int n = recv(sock, buffer, sizeof(buffer), 0);

        if (n == SOCKET_ERROR) {

            // WSAGetLastError() retrieves the latest Winsock error code.
            // != means not equal. WSAETIMEDOUT means receive timed out.
            if (WSAGetLastError() != WSAETIMEDOUT) {
                cout << "Receiving failed\n";
                return; // Other network errors stop transmission.
            }

            cout << "Response timeout\n";
            continue; // Skip remaining statements; try next iteration.
            // On timeout, retry the current transmitted codeword.
        }

        string reply(buffer, n); // Convert received bytes into a string.

        cout << "Receiver Response: " << reply << endl;

        if (reply == "ACK") {

            cout << "Transmission successful\n";
            return; // Successfully finished; no more attempts.
        }

        if (reply == "NACK") {

            cout << "Retransmitting original codeword\n";

            transmitted = original; // Restore uncorrupted data for retry.
        }
    }

    cout << "Transmission failed\n"; // No ACK after three attempts.
}

// =============================================================
// 4. MAIN FUNCTION - PROGRAM ENTRY POINT
// =============================================================
// int: returns an exit status to the operating system.
// argc: number of command-line arguments, including executable name.
// argv: array of pointers to argument strings (char*).
// Example: .\4.exe send 1011001 5
// argc=4, argv[0]=.\4.exe, argv[1]=send,
// argv[2]=1011001, argv[3]=5.
int main(int argc, char* argv[]) {

    if (argc < 2) { // Need at least executable name and mode.
        cout << "crc.exe recv\n";
        cout << "crc.exe send 1011001 5\n";
        return 1; // Nonzero exit status indicates failure.
    }

    string mode = argv[1]; // Select sender or receiver mode.

    // WSADATA is a structure storing Windows socket library information.
    WSADATA wsa;

    // WSAStartup(version, pointer to WSADATA) initializes Winsock.
    // MAKEWORD(2, 2) requests Winsock version 2.2.
    // &wsa lets Winsock fill the structure. Return 0 means success.
    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) {
        cout << "Winsock initialization failed\n";
        return 1;
    }

    // socket(address family, socket type, protocol).
    // AF_INET = IPv4; SOCK_DGRAM = datagram socket (UDP here).
    // 0 = automatically choose the appropriate protocol.
    // SOCKET is a Winsock socket handle type.
    SOCKET sock = socket(AF_INET, SOCK_DGRAM, 0);

    if (sock == INVALID_SOCKET) { // Socket creation failed.
        cout << "Socket creation failed\n";
        WSACleanup(); // Release initialized Winsock resources.
        return 1;
    }

    sockaddr_in address = {}; // IPv4 address structure, zero-initialized.

    address.sin_family = AF_INET; // IPv4 address family.
    address.sin_port = htons(PORT); // Host-to-network short: port byte order.
    // inet_addr converts dotted IPv4 text into a network-order address.
    // 127.0.0.1 is loopback: sender and receiver run on the same PC.
    address.sin_addr.s_addr = inet_addr("127.0.0.1");

    if (mode == "recv") {

        receiver(sock, address); // Arguments passed to receiver parameters.
    }

    // Sender must have at least mode and binary data.
    else if (mode == "send" && argc >= 3) {

        string data = argv[2]; // Binary message from command line.
        int error = 0; // Default: do not corrupt a bit.

        if (argc >= 4)
            error = atoi(argv[3]); // Convert optional text to integer.
            // atoi is simple but does not reliably validate numeric text.

        DWORD timeout = 3000; // Windows unsigned 32-bit type; milliseconds.

        // || means logical OR: reject if any condition is true.
        // empty() checks if the string contains no characters.
        // Limit input to 1000 bits; allow only binary digits.
        // Error position must be between 0 and codeword length (data+3).
        if (data.empty() || data.size() > 1000 ||
            data.find_first_not_of("01") != string::npos ||
            error < 0 || error > (int)data.size() + 3) {

            cout << "Invalid data or error position\n";
        }
        // connect(socket, destination pointer, destination size).
        // UDP connect sets a default peer; it does NOT perform a TCP
        // handshake or make UDP reliable. It enables send() and recv().
        else if (connect(sock, (sockaddr*)&address,
                         sizeof(address)) == SOCKET_ERROR) {

            cout << "Connection setup failed\n";
        }
        // setsockopt(socket, level, option, value pointer, value size).
        // SOL_SOCKET: option applies at socket level.
        // SO_RCVTIMEO: maximum blocking receive wait in milliseconds.
        // (char*)&timeout: pointer cast to the byte type required by API.
        // sizeof(timeout): number of bytes in the DWORD value.
        else if (setsockopt(sock, SOL_SOCKET, SO_RCVTIMEO,
                           (char*)&timeout, sizeof(timeout))
                           == SOCKET_ERROR) {

            cout << "Timeout setup failed\n";
        }
        else {

            sender(sock, data, error); // Call with actual argument values.
        }
    }
    else {
        cout << "Invalid command\n";
    }

    closesocket(sock); // Release socket handle.
    WSACleanup(); // Release Winsock resources after normal completion.

    return 0; // Normal exit status (original program convention).
}

/*
===============================================================
5. PRACTICAL EXECUTION (WINDOWS POWERSHELL)
===============================================================
1. cd D:\cn_exam_practical\4_th
2. g++ -std=c++14 4.cpp -o 4.exe -lws2_32
   -std=c++14 selects C++14; -o names the output executable;
   -lws2_32 links the Windows Winsock library.
3. Open Wireshark, choose Adapter for loopback traffic capture,
   start capture and apply display filter: udp.port == 5001
4. Terminal 1: .\4.exe recv
5. Terminal 2 (same folder):
   .\4.exe send 1011001 0
   .\4.exe send 1011001 5
   .\4.exe send 11010110 3
6. Observe codeword, error detection, NACK, resend and ACK.
7. Expand UDP and Data in Wireshark. The payload is ASCII text
   representing bits, not packed binary bits. ACK/NACK are text too.
8. Stop capture and save as crc_capture.pcapng.
9. Stop receiver with Ctrl+C.

===============================================================
6. DRY RUN - CRC DIVISION AND RETRANSMISSION
===============================================================
Input data: 1011001; generator: 1011; append 000: 1011001000.
 XOR at index 0: 0000001000
 XOR at index 6: 0000000011
Remainder: 011; valid codeword: 1011001011
Flip position 5: 1011101011
Receiver remainder for corrupted word: 111
Receiver sends NACK; sender resends 1011001011; remainder 000; ACK.

===============================================================
7. QUICK VIVA QUESTIONS AND ANSWERS
===============================================================
Q: What is CRC?
A: Cyclic Redundancy Check, an error detection technique based on
   modulo-2 polynomial division.
Q: Why append three zeros?
A: The generator has four bits and degree three. The remainder
   therefore needs three bits.
Q: Why XOR instead of subtraction?
A: Modulo-2 subtraction uses XOR without borrowing.
Q: What is a codeword?
A: Original data followed by the CRC remainder.
Q: Does CRC correct errors directly?
A: No. This program obtains a clean copy by retransmission.
Q: Does remainder 000 guarantee no corruption?
A: No. Some error patterns are undetectable, but this generator
   detects every single-bit error in these codewords.
Q: What are ACK and NACK?
A: Positive and negative application-level acknowledgements.
Q: Why use UDP and connect() together?
A: connect() sets a default UDP peer; there is no handshake.
Q: Why recvfrom() on receiver but recv() on sender?
A: Receiver must discover sender address to reply; sender already
   has a default peer configured through connect().
Q: What is timeout?
A: Maximum wait of 3000 ms for a response to a send attempt.
Q: What is a parameter versus an argument?
A: Parameter is a variable in a function declaration, e.g. int error.
   Argument is the value/expression supplied in a function call.
Q: Why keep original and transmitted separately?
A: To preserve a clean copy while simulating corruption.
Q: Is this a fully reliable transport protocol?
A: No. It has limited retries but no sequence numbers or duplicate
   suppression. UDP itself does not guarantee delivery.

===============================================================
8. ALGORITHMS (AT THE END FOR EXAM REVISION)
===============================================================
MAIN ALGORITHM
1. Start and read command-line arguments.
2. Initialize Winsock and create an IPv4 UDP socket.
3. Set loopback IP 127.0.0.1 and port 5001.
4. If mode is recv, call receiver function.
5. If mode is send, validate binary data and error position.
6. Set default UDP peer and receive timeout; call sender function.
7. Close socket and clean up Winsock on normal exit.
8. Stop.

CRC DIVISION ALGORITHM
1. Take binary data and generator 1011.
2. Scan data from left to right while four bits remain.
3. If current bit is 1, XOR four bits with generator.
4. Otherwise skip the current position.
5. Move one position right and repeat.
6. Return the last three bits as remainder.

SENDER ALGORITHM
1. Read binary data and optional error position.
2. Append three zeros and perform CRC division.
3. Append remainder to original data to generate valid codeword.
4. Make a separate copy; flip requested bit if error is nonzero.
5. Send the copy using UDP and wait for receiver response.
6. If ACK arrives, finish successfully.
7. If NACK arrives, restore original valid codeword for next attempt.
8. If timeout occurs, retry the current codeword.
9. Repeat until ACK, fatal socket error, or three attempts are used.
10. If no ACK after three attempts, report transmission failed.

RECEIVER ALGORITHM
1. Bind UDP socket to loopback IP and port 5001.
2. Wait for a UDP datagram and store sender's address.
3. Validate that received codeword contains binary digits and is
   at least four bits long.
4. Divide valid codeword by generator 1011.
5. If remainder is 000, extract original data and prepare ACK.
6. Otherwise prepare NACK and report error.
7. Send response to the source address and port.
8. Repeat from step 2 until stopped or receiving fails.
===============================================================
*/
