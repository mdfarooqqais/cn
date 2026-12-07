/*
 PRACTICAL 6: GO-BACK-N ARQ USING UDP AND WIRESHARK

 Aim: Send several frames before waiting for acknowledgments (ACKs).
 If a frame is lost, retransmit the outstanding frames from the window base.
 This is a Windows Winsock program using two terminals on the same PC.

 Read main() first, then sender(), then receiver().
 Comments explain the original program without changing its logic.
*/

#include <iostream>  // cout: display output; endl: newline and flush output.
#include <string>    // string, substr(), size(), empty(), to_string().
#include <cstdlib>   // atoi(): convert a C-style string to an integer.
#include <winsock2.h> // Windows socket types, constants and functions.
#include <ws2tcpip.h> // Additional TCP/IP networking declarations.
using namespace std; // Allows string and cout instead of std::string and std::cout.

// const means the value cannot be changed after initialization.
const int WINDOW = 4;  // Maximum number of outstanding frames at a time.
const int MOD = 8;     // Sequence numbers are 0 to 7 (3 bits: 2^3 = 8).
const int PORT = 5003; // UDP port used by the receiver.

// ================================================================
// 1. RECEIVER FUNCTION
// ================================================================
// void: this function returns no value.
// SOCKET sock: handle identifying the UDP socket created in main().
// sockaddr_in address: IPv4 address structure containing IP and port.
// Both parameters are passed by value (copies are received).
void receiver(SOCKET sock, sockaddr_in address) {

    // bind() assigns the local IP address and port to the socket.
    // Arguments: socket, pointer to address, size of address in bytes.
    // & obtains the memory address; (sockaddr*) casts the pointer to
    // the generic socket address type required by Winsock.
    // == compares values; SOCKET_ERROR indicates a failed socket call.
    if (bind(sock, (sockaddr*)&address,
             sizeof(address)) == SOCKET_ERROR) {

        cout << "Bind failed\n"; // \n starts a new line.
        return;                 // Exit this void function immediately.
    }

    int expected = 0;    // Next sequence number that receiver will accept.
    string receivedData; // Initially empty; stores accepted characters.

    cout << "Receiver waiting...\n";

    // Infinite loop: keep receiving frames until a socket error or Ctrl+C.
    while (true) {

        char buffer[100]; // Array with space for 100 received bytes.

        sockaddr_in sender = {}; // Zero-initialized address of remote sender.
        int len = sizeof(sender); // Size of sender address; recvfrom updates it.

        // recvfrom() receives a UDP datagram and obtains its source address.
        // 1. sock: socket to receive from.
        // 2. buffer: destination memory for incoming bytes.
        // 3. sizeof(buffer): maximum bytes to receive (100).
        // 4. 0: no special receive flags.
        // 5. (sockaddr*)&sender: where to store source IP and port.
        // 6. &len: pointer to the address length (input/output parameter).
        // Return value n is the number of bytes received, or SOCKET_ERROR.
        int n = recvfrom(sock, buffer, sizeof(buffer),
                         0, (sockaddr*)&sender, &len);

        if (n == SOCKET_ERROR) {
            cout << "Receiving failed\n";
            break; // Exit the nearest while loop.
        }

        // Construct a string from exactly n bytes; no null terminator needed.
        string frame(buffer, n);

        // Frame format: "DATA 2 C" (8 characters).
        // Index:        01234567
        // size() returns string length; substr(start, count) extracts text.
        // || means logical OR; != means not equal.
        // Short-circuit OR: if size is wrong, later checks are not evaluated.
        // Character comparisons check whether the sequence is '0' through '7'.
        if (frame.size() != 8 ||
            frame.substr(0, 5) != "DATA " ||
            frame[5] < '0' || frame[5] > '7' ||
            frame[6] != ' ')

            continue; // Ignore malformed frame; start the next loop iteration.

        int seq = frame[5] - '0'; // Convert digit character to int: '2'-'0'=2.
        char data = frame[7];      // Extract the character carried by the frame.

        cout << "\nReceived Frame " << seq
             << ": " << data << endl;

        // Go-Back-N receiver accepts ONLY the next expected frame.
        // It does not buffer out-of-order frames (receiver window = 1).
        if (seq == expected) {

            receivedData += data; // Append one character to the string.

            cout << "Received Data: "
                 << receivedData << endl;

            // % is modulo (remainder). After 7, the next sequence is 0.
            expected = (expected + 1) % MOD;
        }
        else {
            cout << "Out-of-order frame discarded\n";
        }

        // Cumulative ACK identifies the last correctly received IN-ORDER frame.
        // Example: expected=2 means frames 0 and 1 were accepted; ACK 1.
        // Adding MOD avoids a negative result when expected=0: last=7.
        // At startup ACK 7 represents the preceding sequence, not accepted data.
        int last = (expected + MOD - 1) % MOD;

        // to_string(int) converts an integer to text; + joins strings.
        string ack = "ACK " + to_string(last); // Example: "ACK 1".

        // sendto() sends a UDP datagram to the specified destination.
        // 1. sock: local UDP socket.
        // 2. ack.c_str(): pointer to the string's character bytes.
        // 3. ack.size(): number of bytes to send (excluding terminator).
        // 4. 0: no special send flags.
        // 5. (sockaddr*)&sender: destination is the source of received frame.
        // 6. len: length of destination address structure.
        if (sendto(sock, ack.c_str(), ack.size(), 0,
                   (sockaddr*)&sender, len) == SOCKET_ERROR) {

            cout << "ACK sending failed\n";
            continue; // Keep receiver running even if sending an ACK fails.
        }

        cout << "Sent: " << ack << endl;
    }
}

// ================================================================
// 2. SENDER FUNCTION
// ================================================================
// sock: connected UDP socket (default destination already set in main).
// data: message to send, e.g. "ABCDEFGH"; one character per frame.
// lostFrame: zero-based ABSOLUTE frame index to skip once; -1 means no loss.
// Example call: sender(sock, data, lostFrame) from main().
void sender(SOCKET sock, string data, int lostFrame) {

    int total = data.size(); // Total number of characters/frames to send.

    int base = 0;    // Absolute index of oldest unacknowledged frame.
    int next = 0;    // Absolute index of next frame to send.
    int retries = 0; // Number of receive timeouts since last window advance.

    bool lossOccurred = false; // bool stores true or false; skip only once.

    cout << "Window Size: " << WINDOW << endl;

    // Continue until every frame has been cumulatively acknowledged.
    while (base < total) {

        // Send while there is space in the window AND data remains.
        // && means logical AND (both conditions must be true).
        // With base=0 and WINDOW=4, eligible indexes are 0,1,2,3.
        // next-base counts outstanding frames, including a simulated loss.
        while (next < base + WINDOW && next < total) {

            int seq = next % MOD; // Convert absolute index to sequence 0..7.

            // ! means logical NOT. Simulate loss only the first time.
            if (next == lostFrame && !lossOccurred) {

                cout << "Frame " << seq
                     << " intentionally lost\n";

                lossOccurred = true; // Do not skip this frame on retransmission.
            }
            else {

                // Build an 8-character frame, e.g. "DATA 2 C".
                // data[next] selects the character at zero-based index next.
                string frame = "DATA " + to_string(seq)
                               + " " + data[next];

                cout << "Sending Frame " << seq
                     << ": " << data[next] << endl;

                // send(socket, pointer to data, byte count, flags).
                // connect() in main sets the default remote UDP address,
                // so send() does not need an explicit destination address.
                if (send(sock, frame.c_str(),
                         frame.size(), 0) == SOCKET_ERROR) {

                    cout << "Sending failed\n";
                    return; // Stop sender function if sending fails.
                }
            }

            next++; // Increment next by 1, even when frame loss is simulated.
        }

        // Window is full or all remaining frames have been attempted.
        // Wait for a cumulative acknowledgment.
        char buffer[100]; // Temporary storage for incoming ACK bytes.

        // recv(socket, buffer, maximum bytes, flags).
        // Returns received byte count or SOCKET_ERROR.
        // SO_RCVTIMEO in main limits each blocking receive to 2000 ms.
        int n = recv(sock, buffer, sizeof(buffer), 0);

        if (n == SOCKET_ERROR) {

            // WSAGetLastError() returns the last Winsock error code.
            // WSAETIMEDOUT specifically means receive timed out.
            if (WSAGetLastError() != WSAETIMEDOUT) {
                cout << "Receiving failed\n";
                return; // A different socket error is not treated as a timeout.
            }

            cout << "\nTimeout occurred\n";
            cout << "Go back to Frame "
                 << base % MOD << endl;

            retries++; // Count this timeout.

            // On the third timeout without progress, abort the transmission.
            // Thus at most two timeout-triggered retransmission rounds occur
            // between successful window advances.
            if (retries >= 3) {
                cout << "Retry limit reached\n";
                return;
            }

            // Main Go-Back-N operation: return to oldest unacknowledged index.
            // The next outer iteration sends frames from base again.
            next = base;

            continue; // Restart outer while loop, skipping ACK processing.
        }

        string ack(buffer, n); // Make a string using exactly n received bytes.

        // Valid ACK must be 5 characters: "ACK 0" through "ACK 7".
        // Index:                        01234
        if (ack.size() != 5 ||
            ack.substr(0, 4) != "ACK " ||
            ack[4] < '0' || ack[4] > '7')

            continue; // Ignore malformed acknowledgment.

        int ackNum = ack[4] - '0'; // Convert ACK digit to integer.

        cout << "Received: " << ack << endl;

        // CUMULATIVE ACK FORMULA (important for viva):
        // base % MOD: sequence number of oldest outstanding frame.
        // ackNum - base % MOD: distance from base to acknowledged sequence.
        // + MOD and % MOD: make distance wrap correctly from 7 to 0.
        // + 1: include the acknowledged frame itself in the count.
        // Example base=0, ACK 2: (2-0+8)%8+1 = 3 frames acknowledged.
        // Example base=7, ACK 0: (0-7+8)%8+1 = 2 frames acknowledged.
        // Example base=2, duplicate ACK 1: advance=8, outside window.
        int advance =
            (ackNum - base % MOD + MOD) % MOD + 1;

        // Accept ACK only if it covers frames within the outstanding range.
        // next-base is the number of outstanding frame indexes.
        if (advance <= next - base) {

            base += advance; // Slide window forward by acknowledged count.
            retries = 0;     // Successful progress resets timeout counter.

            cout << "Window Base: " << base << endl;
        }
        else {
            cout << "Duplicate ACK ignored\n";
        }
    }

    cout << "\nAll frames transmitted successfully\n";
}

// ================================================================
// 3. MAIN FUNCTION (PROGRAM ENTRY POINT)
// ================================================================
// int: main returns an integer exit status to the operating system.
// argc: argument count, including executable name.
// argv: array of pointers to C-style argument strings.
// Example: .\6.exe send ABCDEFGH 2
// argc=4, argv[0]=executable, argv[1]="send", argv[2]="ABCDEFGH", argv[3]="2".
int main(int argc, char* argv[]) {

    // At least one command argument (recv or send) is required.
    if (argc < 2) {
        cout << "gbn.exe recv\n";
        cout << "gbn.exe send ABCDEFGH 2\n";
        return 1; // Nonzero exit status indicates failure here.
    }

    string mode = argv[1]; // Convert command argument into a C++ string.

    // WSADATA is a structure that receives information about Winsock.
    WSADATA wsa;

    // WSAStartup(version, pointer to WSADATA) initializes Windows networking.
    // MAKEWORD(2,2) requests Winsock version 2.2.
    // &wsa allows the function to write information into the structure.
    // WSAStartup returns 0 on success.
    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) {
        cout << "Winsock initialization failed\n";
        return 1;
    }

    // socket(address family, socket type, protocol).
    // AF_INET: IPv4; SOCK_DGRAM: datagrams (UDP here); 0: default protocol.
    // SOCKET is the Winsock type used to hold the socket handle.
    SOCKET sock = socket(AF_INET, SOCK_DGRAM, 0);

    // INVALID_SOCKET indicates that creation failed.
    if (sock == INVALID_SOCKET) {
        cout << "Socket creation failed\n";
        WSACleanup(); // Release initialized Winsock resources.
        return 1;
    }

    sockaddr_in address = {}; // IPv4 address structure; initialize fields to zero.

    // Dot operator accesses structure members.
    address.sin_family = AF_INET; // Set IPv4 address family.
    address.sin_port = htons(PORT); // Host TO Network Short: port byte order.
    // inet_addr converts dotted IPv4 text into network-order binary address.
    // 127.0.0.1 is loopback: both processes run on the same computer.
    address.sin_addr.s_addr = inet_addr("127.0.0.1");

    if (mode == "recv") {

        // Arguments: actual socket handle and local address structure.
        receiver(sock, address);
    }
    else if (mode == "send" && argc >= 3) {

        string data = argv[2]; // Message supplied on the command line.
        int lostFrame = -1;    // Default: no intentional frame loss.

        if (argc >= 4)
            lostFrame = atoi(argv[3]); // Convert text "2" into integer 2.

        // DWORD is a Windows unsigned 32-bit integer type.
        DWORD timeout = 2000; // Receive timeout in milliseconds = 2 seconds.

        // empty() returns true for an empty string.
        // (int) is an explicit cast: convert size() result to int.
        // Valid lostFrame: -1 or an index from 0 to data.size()-1.
        if (data.empty() || lostFrame < -1 ||
            lostFrame >= (int)data.size()) {

            cout << "Invalid data or lost frame\n";
        }
        // connect(socket, address pointer, address size).
        // With UDP, connect sets a default peer; no TCP handshake occurs.
        // It also restricts incoming datagrams to that peer.
        else if (connect(sock, (sockaddr*)&address,
                         sizeof(address)) == SOCKET_ERROR) {

            cout << "Connection setup failed\n";
        }
        // setsockopt(socket, option level, option name, value pointer, value size).
        // SOL_SOCKET: socket-level option; SO_RCVTIMEO: receive timeout.
        // (char*)&timeout: pointer to option bytes in Winsock's required type.
        // sizeof(timeout): size of the timeout value in bytes.
        else if (setsockopt(sock, SOL_SOCKET, SO_RCVTIMEO,
                           (char*)&timeout, sizeof(timeout))
                           == SOCKET_ERROR) {

            cout << "Timeout setup failed\n";
        }
        else {

            sender(sock, data, lostFrame); // Start Go-Back-N transmission.
        }
    }
    else {
        cout << "Invalid command\n";
    }

    closesocket(sock); // Close the socket and release its resources.
    WSACleanup();      // Balance successful WSAStartup initialization.

    return 0; // Normal exit from main (also used after some reported errors).
}

/*
====================================================================
4. QUICK VIVA REVISION
====================================================================
Q: What is Go-Back-N ARQ?
A: A sliding-window error recovery protocol. The sender can send several
   frames before waiting; the receiver accepts only in-order frames.

Q: What is ARQ?
A: Automatic Repeat Request: use acknowledgments and retransmission to
   recover from transmission failures.

Q: What are WINDOW and MOD?
A: WINDOW=4 allows four outstanding frames. MOD=8 gives sequence 0..7.
   Three bits represent eight sequence numbers. In conventional GBN,
   maximum sender window = 2^m - 1 (7 for m=3). This program uses 4.

Q: What are base, next and expected?
A: base = oldest unacknowledged absolute index; next = next absolute
   index to attempt; expected = next receiver sequence number (0..7).

Q: What is a cumulative ACK?
A: ACK k confirms all in-order frames through sequence k in the current
   sequence context, not just frame k.

Q: Why use modulo?
A: Sequence numbers repeat from 0 after 7, while base and next keep
   tracking absolute message positions.

Q: Why discard out-of-order frames?
A: GBN receiver window is 1. It accepts only the next expected frame.

Q: What happens after a timeout?
A: next=base; all outstanding frames are attempted again in order.

Q: Is lostFrame=2 the second frame?
A: No. Indexes start at 0. It skips the third character (C in ABCDEFGH).

Q: Difference between One Bit ARQ, GBN and Selective Repeat?
A: One Bit ARQ: one outstanding frame. GBN: multiple outstanding frames,
   cumulative ACKs and retransmission from base. Selective Repeat:
   individual ACKs, buffers out-of-order frames and selectively resends.

Q: Why UDP?
A: UDP does not automatically retransmit lost packets or guarantee order,
   so the program can demonstrate its own reliability mechanism.

Q: Why use connect() with UDP?
A: It sets the default peer for send()/recv(); UDP remains connectionless.

Q: Difference between bind() and connect()?
A: bind sets local IP/port; UDP connect sets the default remote peer.

Q: Difference between recv() and recvfrom()?
A: recv receives bytes; recvfrom can also return sender IP and port.

Q: What is c_str()?
A: Returns a pointer to the string's null-terminated character storage.
   send uses the explicit byte count, not the null terminator.

Q: What is the timeout and retry limit?
A: Each recv waits up to 2 seconds. Three timeouts without window progress
   cause abort; the first two trigger retransmission.

Q: Does this implement a full production GBN protocol?
A: No. This is a classroom demonstration. It uses per-receive timeouts
   rather than a dedicated oldest-frame timer, assumes a single session,
   and does not implement application-level CRC, session IDs, or protection
   against arbitrarily delayed ACKs from earlier sequence-number cycles.
   UDP itself has a transport checksum. Restart receiver for each test.

====================================================================
5. DRY RUN: ABCDEFGH, lostFrame=2
====================================================================
Illustrative order (actual ACK arrival order and console interleaving can vary).

Step  Sender operation                 Receiver operation
----  -------------------------------  ------------------------------
1     Send DATA 0 A                    Accept A, expected=1, ACK 0
2     Send DATA 1 B                    Accept B, expected=2, ACK 1
3     Skip DATA 2 C once               No frame arrives
4     Send DATA 3 D                    Discard D, repeat ACK 1
5     Process ACK 0: base=1; send E    Discard E, repeat ACK 1
6     Process ACK 1: base=2; send F    Discard F, repeat ACK 1
7     Ignore repeated ACK 1            Still expects sequence 2
8     Timeout; next=base=2             Received data is AB
9     Resend DATA 2 C, 3 D, 4 E, 5 F   Accept C,D,E,F; ACK 2,3,4,5
10    ACKs slide window; send G,H      Accept G,H; ACK 6,7
11    Final base=8, total=8            Received data ABCDEFGH

Important calculations:
  base=2, next=6, ACK 1:
    advance=(1-2+8)%8+1=8; outstanding=4; ignore duplicate.
  base=2, next=6, ACK 3:
    advance=(3-2+8)%8+1=2; outstanding=4; base becomes 4.
  Wraparound: base=7, ACK 0, next=9:
    advance=(0-7+8)%8+1=2; base becomes 9.

====================================================================
6. PRACTICAL EXECUTION AND WIRESHARK
====================================================================
1. Open PowerShell:
   cd D:\cn_exam_practical\6_th
2. Compile (Windows MinGW g++):
   g++ -std=c++14 6.cpp -o 6.exe -lws2_32
   -std=c++14 selects the C++14 language standard.
   -o 6.exe names the output executable.
   -lws2_32 links the Windows Winsock library.
3. Open Wireshark and start capture on Adapter for loopback traffic capture.
   Display filter: udp.port == 5003
4. Normal transmission:
   Terminal 1: .\6.exe recv
   Terminal 2: .\6.exe send ABCDEFGH -1
5. Stop receiver using Ctrl+C. Restart it for the loss test:
   Terminal 1: .\6.exe recv
   Terminal 2: .\6.exe send ABCDEFGH 2
6. Restart receiver for optional wraparound test:
   Terminal 1: .\6.exe recv
   Terminal 2: .\6.exe send ABCDEFGHIJKL 3
7. Observe DATA and ACK datagrams, repeated ACKs and retransmission.
   Select a packet and expand UDP and Data. An intentionally skipped
   frame does not appear in capture until retransmission.
8. Stop capture and save as gbn_capture.pcapng. Stop receiver with Ctrl+C.

====================================================================
7. ALGORITHM (FOR PRACTICAL RECORD AND VIVA)
====================================================================

MAIN ALGORITHM
1. Start and read command-line arguments.
2. Initialize Winsock version 2.2 and create an IPv4 UDP socket.
3. Set loopback IP 127.0.0.1 and port 5003.
4. If mode is recv, call receiver().
5. If mode is send, read message and optional loss index; validate them.
6. Set default UDP peer and receive timeout of 2000 milliseconds.
7. Call sender().
8. Close socket, clean up Winsock and stop.

SENDER ALGORITHM
1. Initialize base=0, next=0, retries=0 and lossOccurred=false.
2. While base is less than total number of frames:
   a. While next is less than base+WINDOW and less than total:
      i.   Compute seq=next%MOD.
      ii.  If next equals selected loss index and loss has not occurred,
           skip sending once; otherwise send DATA seq character.
      iii. Increment next.
   b. Wait for cumulative ACK using recv().
   c. If receive times out, increment retries; abort on third timeout.
      Otherwise set next=base and repeat step 2.
   d. If another socket error occurs, abort.
   e. Validate ACK and obtain ackNum.
   f. Calculate advance=(ackNum-base%MOD+MOD)%MOD+1.
   g. If advance <= next-base, update base+=advance and reset retries.
      Otherwise ignore duplicate/out-of-window ACK.
3. When base reaches total, display successful transmission and stop.

RECEIVER ALGORITHM
1. Bind UDP socket to local IP and port.
2. Initialize expected=0 and receivedData as empty string.
3. Receive frame and source address using recvfrom().
4. Validate frame format; discard invalid frames.
5. Extract sequence number and character.
6. If sequence equals expected, append character and update
   expected=(expected+1)%MOD. Otherwise discard out-of-order data.
7. Compute last=(expected+MOD-1)%MOD.
8. Send cumulative ACK last to sender using sendto().
9. Repeat from step 3 until stopped or receive fails.

RESULT: Go-Back-N ARQ error recovery is demonstrated using UDP and
        packet analysis with Wireshark.
====================================================================
*/
