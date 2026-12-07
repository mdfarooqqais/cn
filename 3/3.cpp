/*
 PRACTICAL 3: HAMMING CODE USING UDP SOCKETS
 Aim: Detect and correct a single-bit error in 7/8-bit ASCII data,
      transmit the code using UDP, and observe packets in Wireshark.

 BASIC CONCEPTS
 7 data bits + 4 parity bits = 11 bits (Hamming 11,7).
 8 data bits + 4 parity bits = 12 bits (Hamming 12,8).
 Parity bits occupy positions 1, 2, 4 and 8 (powers of two).
 Even parity means each parity group must contain an even number of 1s.
 LSB = least significant bit (weight 1).
 MSB = most significant bit (highest weight).
 UDP is connectionless: no connect(), listen() or accept() is needed.
 This program uses Windows Winsock and the loopback IP 127.0.0.1.
*/

#include <iostream>   // cout: display output; endl: newline and flush.
#include <string>     // string class and its member functions.
#include <cstdlib>    // atoi(): convert C-style text into an integer.
#include <winsock2.h> // Windows socket types, constants and functions.
#include <ws2tcpip.h> // Additional TCP/IP networking declarations.
using namespace std;  // Allows cout and string instead of std::cout, std::string.

const int PORT = 5000; // const: value cannot change. UDP destination/local port.

// ============================================================
// 1. CHECK PARITY POSITION
// ============================================================
// Parameter i: Hamming bit position, starting from 1.
// Return type bool: true or false.
bool isParity(int i) {
    // == compares values; || means logical OR.
    // True if i is any of the four parity positions.
    return i == 1 || i == 2 || i == 4 || i == 8;
}

// ============================================================
// 2. CONVERT DECIMAL POSITION TO FOUR BINARY DIGITS
// ============================================================
// Parameter n: decimal number (here, a Hamming bit position).
// Passed by value: changing n does not change the caller's variable.
// Returns a string, e.g. toBinary(5) returns "0101".
string toBinary(int n) {
    string binary = ""; // Initially empty text.

    // Run four times: i starts at 0, i < 4 is the condition,
    // i++ increases i by 1 after every iteration.
    for (int i = 0; i < 4; i++) {
        // n % 2 gives the remainder (0 or 1).
        // Adding '0' converts 0/1 to character codes for '0'/'1'.
        // char(...) converts the numeric value into a character.
        // + binary puts the new digit BEFORE existing digits.
        binary = char(n % 2 + '0') + binary;

        n = n / 2; // Integer division removes the lowest binary digit.
    }

    return binary; // Send the four-character result back to the caller.
}

// ============================================================
// 3. CHECK MEMBERSHIP IN A PARITY GROUP
// ============================================================
// position: bit position to test; p: parity position (1, 2, 4, 8).
// Example: inGroup(5, 1) returns true because 0101 ends in 1.
bool inGroup(int position, int p) {
    string binary = toBinary(position); // Argument: position.

    // String indices start at 0. Four binary digits have indices 0..3.
    // Each parity group corresponds to a particular binary digit.
    if (p == 1)
        return binary[3] == '1'; // Rightmost digit, weight 1.

    if (p == 2)
        return binary[2] == '1'; // Weight 2.

    if (p == 4)
        return binary[1] == '1'; // Weight 4.

    if (p == 8)
        return binary[0] == '1'; // Leftmost digit, weight 8.

    return false; // Invalid parity position.
}

// ============================================================
// 4. ENCODE: GENERATE HAMMING CODE
// ============================================================
// ch: character to encode. unsigned char stores byte values 0..255
//     on Windows, avoiding negative character values.
// bits: number of data bits (7 or 8).
// Returns the complete Hamming code as a string of 0s and 1s.
string encode(unsigned char ch, int bits) {
    // Array of 13 integers, all initialized to zero by {}.
    // Valid indices 0..12. Index 0 is deliberately unused so that
    // array indices match Hamming positions directly.
    int code[13] = {};
    int total = bits + 4; // Total number of data and parity bits.
    int data = ch;       // Convert character to its numeric byte value (A = 65).

    // Insert data bits from LSB to MSB, skipping parity positions.
    for (int i = 1; i <= total; i++) {
        if (!isParity(i)) { // ! means NOT: true for non-parity positions.
            code[i] = data % 2; // Extract lowest remaining binary bit.
            data = data / 2;    // Remove that bit for the next iteration.
        }
    }

    // Calculate parity bits one at a time: p = 1, 2, 4, 8.
    // p *= 2 is shorthand for p = p * 2.
    for (int p = 1; p <= 8; p *= 2) {
        int count = 0; // Count 1s in the current parity group.

        for (int i = 1; i <= total; i++) {
            // && means AND: both conditions must be true.
            // != means not equal. Exclude the parity bit itself.
            if (inGroup(i, p) && i != p) {
                if (code[i] == 1)
                    count++; // Increase the number of 1s by one.
            }
        }

        // If count is odd, insert 1; if even, insert 0.
        // This makes the total number of 1s in the group even.
        code[p] = count % 2;
    }

    string result; // Default-constructed empty string.

    for (int i = 1; i <= total; i++)
        result += char(code[i] + '0'); // Append one character to result.

    return result; // Return the completed codeword.
}

// ============================================================
// 5. DECODE: DETECT ERROR, CORRECT IT AND RECOVER CHARACTER
// ============================================================
// s: received Hamming code string, passed by value.
// void means this function returns no value; it displays the result.
void decode(string s) {
    int total = s.size(); // size() returns the number of characters.
    int code[13] = {};    // Integer array for received bits.
    int error = 0;        // Syndrome: sum of failed parity positions.

    // Reject lengths other than 11 or 12, and non-binary characters.
    // find_first_not_of("01") searches for a character other than 0/1.
    // string::npos means no such character was found.
    // :: is the scope resolution operator: npos belongs to string.
    if ((total != 11 && total != 12) ||
        s.find_first_not_of("01") != string::npos) {
        cout << "Invalid Hamming Code\n"; // << sends data to output; \n = newline.
        return; // Exit this void function immediately.
    }

    // Convert text digits to integers: '1' - '0' = 1.
    // s is zero-indexed, but code is used from index 1.
    for (int i = 1; i <= total; i++)
        code[i] = s[i - 1] - '0';

    // Recheck each parity group, INCLUDING the parity bit itself.
    for (int p = 1; p <= 8; p *= 2) {
        int count = 0;

        for (int i = 1; i <= total; i++) {
            if (inGroup(i, p)) {
                if (code[i] == 1)
                    count++;
            }
        }

        // An odd count means this parity check failed.
        // += adds to the existing value. Failed groups identify the bit.
        if (count % 2 != 0)
            error += p;
    }

    // A zero syndrome means no error was detected.
    if (error == 0) {
        cout << "No error detected\n";
    }
    else if (error <= total) {
        cout << "Error detected at bit: " << error << endl;

        // Flip the erroneous bit: 1 - 0 = 1; 1 - 1 = 0.
        code[error] = 1 - code[error];
    }
    else {
        // Syndrome outside the codeword cannot be corrected here.
        cout << "Cannot correct error\n";
        return;
    }

    cout << "Corrected Code: ";

    for (int i = 1; i <= total; i++)
        cout << code[i]; // Print all data and parity bits in order.

    // Recover original character using ONLY non-parity positions.
    int ch = 0;     // Accumulated decimal character value.
    int weight = 1; // Binary weights: 1, 2, 4, 8, 16, 32, 64, 128.

    for (int i = 1; i <= total; i++) {
        if (!isParity(i)) {
            ch += code[i] * weight; // Add the contribution of this data bit.
            weight *= 2;            // Move to the next binary weight.
        }
    }

    // Convert recovered numeric value back to a character.
    cout << "\nDecoded Character: " << char(ch) << endl;
}

// ============================================================
// 6. UDP RECEIVER
// ============================================================
// SOCKET sock: handle identifying an already-created Windows socket.
// sockaddr_in address: structure containing IPv4 address and port.
// Both parameters are passed by value.
void receiver(SOCKET sock, sockaddr_in address) {
    // bind() associates the socket with a local IP address and port.
    // Arguments: socket, pointer to address, address structure size.
    // &address obtains the memory address of the structure.
    // (sockaddr*) casts the pointer to the generic socket address type.
    // sizeof(address) gives the size of the structure in bytes.
    // SOCKET_ERROR is the Winsock failure return value (-1).
    if (bind(sock, (sockaddr*)&address,
             sizeof(address)) == SOCKET_ERROR) {
        cout << "Bind failed\n";
        return; // Return to main, which closes the socket.
    }

    cout << "Receiver waiting...\n";

    while (true) { // Infinite loop: receive multiple packets until failure/Ctrl+C.
        char buffer[100]; // Temporary storage for up to 100 received bytes.

        // recvfrom() receives one UDP datagram; normally blocks until arrival.
        // Arguments:
        // 1. sock           : receiving socket.
        // 2. buffer         : memory in which received bytes are stored.
        // 3. sizeof(buffer) : maximum number of bytes to receive (100).
        // 4. 0              : default flags (no special options).
        // 5. NULL           : sender address is not required.
        // 6. NULL           : sender address length is not required.
        // Return n: number of received bytes, or SOCKET_ERROR on failure.
        int n = recvfrom(sock, buffer, sizeof(buffer),
                         0, NULL, NULL);

        if (n == SOCKET_ERROR) {
            cout << "Receiving failed\n";
            break; // Exit the while loop, then return to main.
        }

        // string constructor: copy exactly n bytes from buffer.
        // No null terminator is needed because the length is supplied.
        string code(buffer, n);

        cout << "\nReceived Code: " << code << endl;
        decode(code); // Pass received code to the error-correction function.
    }
}

// ============================================================
// 7. UDP SENDER
// ============================================================
// sock: sending socket; address: destination IP and port.
// ch: character; bits: 7 or 8 data bits; error: bit to flip (0 = none).
void sender(SOCKET sock, sockaddr_in address,
            unsigned char ch, int bits, int error) {
    string code = encode(ch, bits); // Generate original Hamming code.

    cout << "Character: " << ch << endl;
    cout << "Data Bits: " << bits << endl;
    cout << "Original Code: " << code << endl;

    // Simulate a single-bit transmission error before sending.
    if (error > 0) {
        // Hamming positions start at 1; string indices start at 0.
        // So position 5 corresponds to code[4].
        if (code[error - 1] == '0')
            code[error - 1] = '1';
        else
            code[error - 1] = '0';

        cout << "Error Position: " << error << endl;
    }

    cout << "Sending Code: " << code << endl;

    // sendto() sends one UDP datagram to the specified destination.
    // Arguments:
    // 1. sock             : sending socket.
    // 2. code.c_str()     : pointer to the string's C-style character data.
    // 3. code.size()      : number of bytes to send (not including '\0').
    // 4. 0                : default flags.
    // 5. (sockaddr*)&address : pointer to destination IP/port.
    // 6. sizeof(address)  : destination address structure size in bytes.
    // Returns number of bytes sent, or SOCKET_ERROR.
    if (sendto(sock, code.c_str(), code.size(), 0,
               (sockaddr*)&address, sizeof(address))
               == SOCKET_ERROR) {
        cout << "Sending failed\n";
    }
    else {
        // Success means Winsock accepted the datagram for sending.
        // UDP does not guarantee that the receiver actually got it.
        cout << "Packet sent successfully\n";
    }
}

// ============================================================
// 8. MAIN: COMMAND-LINE ARGUMENTS AND SOCKET INITIALIZATION
// ============================================================
// argc: argument count, including executable name.
// argv: array of C-style string pointers containing the arguments.
// Example: .\3.exe send A 7 5
// argc = 5; argv[0] = executable name; argv[1] = "send";
// argv[2] = "A"; argv[3] = "7"; argv[4] = "5".
// int return type: 0 normally indicates success; 1 indicates failure.
int main(int argc, char* argv[]) {
    if (argc < 2) { // Need at least executable name and mode.
        cout << "hamming.exe recv\n";
        cout << "hamming.exe send A 7 5\n";
        return 1;
    }

    string mode = argv[1]; // Convert first user argument into C++ string.

    WSADATA wsa; // Structure to receive Winsock initialization information.

    // WSAStartup() initializes Windows networking before socket operations.
    // MAKEWORD(2, 2) combines two bytes to request Winsock version 2.2.
    // &wsa provides a pointer to the output structure.
    // Return value 0 means initialization succeeded.
    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) {
        cout << "Winsock initialization failed\n";
        return 1;
    }

    // socket() creates a socket and returns its handle.
    // AF_INET: IPv4 address family.
    // SOCK_DGRAM: datagram socket (UDP for IPv4 with protocol 0).
    // 0: automatically select the default protocol for this socket type.
    SOCKET sock = socket(AF_INET, SOCK_DGRAM, 0);

    if (sock == INVALID_SOCKET) { // Winsock constant indicating creation failure.
        cout << "Socket creation failed\n";
        WSACleanup(); // Release Winsock resources initialized by WSAStartup.
        return 1;
    }

    sockaddr_in address = {}; // IPv4 address structure, zero-initialized.

    // Dot operator accesses a member of a structure.
    address.sin_family = AF_INET; // Specify IPv4.
    // htons = host to network short: convert port to network byte order.
    address.sin_port = htons(PORT);
    // inet_addr() converts dotted IPv4 text to its network-order numeric form.
    // 127.0.0.1 is loopback: sender and receiver run on the same computer.
    address.sin_addr.s_addr = inet_addr("127.0.0.1");

    if (mode == "recv") {
        receiver(sock, address); // Arguments: socket and local address.
    }
    else if (mode == "send" && argc >= 4) {
        // argv[2][0] gets the first character of the third argument.
        unsigned char ch = argv[2][0];
        int bits = atoi(argv[3]); // Convert argument text "7" or "8" to integer.
        int error = 0;            // Default: no simulated error.

        if (argc >= 5)
            error = atoi(argv[4]); // Optional fifth argument: error position.

        // Validate: exactly one byte, 7/8 bits, valid 7-bit ASCII,
        // and error position within the codeword (or zero).
        if (string(argv[2]).size() != 1 ||
            (bits != 7 && bits != 8) ||
            (bits == 7 && ch > 127) ||
            error < 0 || error > bits + 4) {
            cout << "Invalid character, bits or error position\n";
        }
        else {
            sender(sock, address, ch, bits, error); // All five actual arguments.
        }
    }
    else {
        cout << "Invalid command\n";
    }

    closesocket(sock); // Release socket handle and associated resources.
    WSACleanup();      // Finish use of Winsock.

    return 0; // End main normally.
}

/*
============================================================
 PRACTICAL EXECUTION (WINDOWS POWERSHELL)
============================================================
1. Navigate to the folder:
   cd D:\cn_exam_practical\3_rd

2. Compile:
   g++ -std=c++14 3.cpp -o 3.exe -lws2_32
   -std=c++14 : use C++14 standard.
   -o 3.exe   : name the output executable.
   -lws2_32   : link Windows Winsock library.

3. Open Wireshark, select Adapter for loopback traffic capture,
   start capturing and apply display filter: udp.port == 5000

4. Terminal 1 (receiver):
   .\3.exe recv

5. Terminal 2 (sender, same folder):
   .\3.exe send A 7 0   (7-bit, no error)
   .\3.exe send A 7 5   (7-bit, error at position 5)
   .\3.exe send A 8 0   (8-bit, no error)
   .\3.exe send A 8 6   (8-bit, error at position 6)
   .\3.exe send A 7     (optional error argument omitted)

   IMPORTANT: IP and port are hardcoded in this program.
   Do NOT supply 127.0.0.1 or 5000 as sender arguments.

6. Verify received code, error position, corrected code and character.
7. In Wireshark expand UDP and inspect packet data (ASCII digits).
8. Save capture as hamming_capture.pcapng.
9. Stop receiver with Ctrl+C.

============================================================
 DRY RUN: CHARACTER A, 7 DATA BITS, ERROR AT POSITION 5
============================================================
 ASCII A = 65 = 1000001 (MSB to LSB).
 Data bits are inserted LSB first at positions 3,5,6,7,9,10,11.
 Position:  1  2  3  4  5  6  7  8  9 10 11
 Type:      P  P  D  P  D  D  D  P  D  D  D
 Data:      -  -  1  -  0  0  0  -  0  0  1

 P1 checks 1,3,5,7,9,11 : two data 1s -> parity 0.
 P2 checks 2,3,6,7,10,11: two data 1s -> parity 0.
 P4 checks 4,5,6,7      : zero data 1s -> parity 0.
 P8 checks 8,9,10,11    : one data 1  -> parity 1.

 Original code: 00100001001
 Sent code:     00101001001 (position 5 flipped)
 Failed groups: P1 and P4.
 Syndrome: 1 + 4 = 5.
 Flip position 5 back to 0.
 Corrected code: 00100001001.
 Recovered value: 1*1 + 1*64 = 65 = A.

============================================================
 QUICK VIVA QUESTIONS
============================================================
 Q: Why four parity bits?
 A: 2^r >= m+r+1. For m=7 or 8, r=4 satisfies this rule.
 Q: Why positions 1,2,4,8?
 A: They are powers of two; each position has a unique binary
    representation that identifies which parity checks cover it.
 Q: What is a syndrome?
 A: The sum of failed parity positions; for a single-bit error,
    it equals the erroneous position.
 Q: Why use code[13]?
 A: To accommodate 12 bits using indices 1..12; index 0 is unused.
 Q: Why use '0' and 0 differently?
 A: '0' is a character; 0 is an integer. Adding/subtracting '0'
    converts between binary digits stored as characters and integers.
 Q: Parameter vs argument?
 A: Parameter is a variable in a function definition (int bits).
    Argument is the actual value supplied at a call (e.g. 7).
 Q: Why UDP instead of TCP?
 A: UDP sends independent datagrams without connection establishment.
 Q: Why bind only the receiver?
 A: Receiver must listen on known port 5000; Winsock automatically
    assigns the sender a local ephemeral port when it sends.
 Q: Is the code correcting errors introduced by the network?
 A: The program intentionally flips a bit before sending to simulate
    an error; Wireshark observes the resulting UDP payload.
 Q: Can Hamming code correct multiple errors?
 A: This basic implementation guarantees correction of one bit only.
    Multiple errors can cause an incorrect correction or go undetected.
    Extended Hamming (SECDED) adds overall parity for double-error detection.
 Q: Is an 8-bit byte always ASCII?
 A: Standard ASCII is 7-bit. The 8-bit mode encodes a byte; values
    above 127 depend on the character encoding, and UTF-8 characters
    may occupy multiple bytes (not accepted by this program).

============================================================
 ALGORITHM (END OF PROGRAM)
============================================================
 A. MAIN ALGORITHM
 1. Start.
 2. Read command-line arguments and select sender or receiver mode.
 3. Initialize Winsock version 2.2.
 4. Create an IPv4 UDP socket.
 5. Set IP address to 127.0.0.1 and port to 5000.
 6. Call receiver() or validate input and call sender().
 7. Close socket and clean up Winsock when the function returns.
 8. Stop.

 B. SENDER / HAMMING ENCODING ALGORITHM
 1. Read character, data-bit count (7/8) and optional error position.
 2. Reserve four parity positions: 1,2,4,8.
 3. Convert character to its decimal byte value.
 4. Extract data bits using remainder by 2 and integer division by 2.
 5. Insert the extracted bits into non-parity positions (LSB first).
 6. For each parity position, count 1s in its group excluding itself.
 7. Set parity bit to count % 2 to obtain even parity.
 8. Convert the integer array to a binary string.
 9. If requested, flip the bit at the specified error position.
10. Send the string as a UDP datagram using sendto().

 C. RECEIVER / HAMMING DECODING ALGORITHM
 1. Bind the socket to loopback IP and port 5000.
 2. Receive a UDP datagram using recvfrom().
 3. Validate codeword length and binary characters.
 4. Convert received string into an integer array.
 5. For each parity group, count all 1s including its parity bit.
 6. If the count is odd, add that parity position to the syndrome.
 7. If syndrome is zero, report no detected error.
 8. Otherwise, if syndrome is a valid position, flip that bit.
    If outside the codeword, report that correction is not possible.
 9. Display corrected codeword.
10. Extract non-parity bits and reconstruct value using binary weights.
11. Convert the value to a character and display it.
12. Repeat from step 2 for additional packets.

 RESULT: Single-bit error detection and correction using Hamming code
         and UDP packet transmission can be demonstrated in Wireshark.
*/
