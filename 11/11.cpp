/*
 PRACTICAL 11 - TCP CALCULATOR AND WIRESHARK
 Aim: Perform arithmetic and trigonometric calculations using TCP sockets.
 The client sends an expression; the server calculates and returns the result.
 Original program logic retained. Comments are for practical and viva revision.
*/

#include <iostream>  // cout, endl: console output
#include <string>    // string, append(), c_str(), to_string()
#include <sstream>   // stringstream: read separate values from a string
#include <cmath>     // acos(), sin(), cos(), pow(), fmod(), fabs(), isfinite()
#include <winsock2.h> // Windows socket types and functions
#include <ws2tcpip.h> // IP address and additional networking declarations
using namespace std; // Allows string, cout, etc. without the std:: prefix.

const int PORT = 5006; // const means the port cannot be changed later.
const double PI = acos(-1.0); // acos(-1) returns pi in radians (about 3.14159).

// ============================================================
// 1. SEND COMPLETE MESSAGE
// ============================================================
// bool: returns true for success, false for failure.
// sock: connected TCP socket (communication endpoint).
// msg: string containing the message to send, passed by value (a copy).
// Example argument values: sendText(sock, "arith 10 + 20").
bool sendText(SOCKET sock, string msg) {

    int total = 0; // Number of bytes successfully accepted by send() so far.

    // TCP send() can accept fewer bytes than requested, so repeat as needed.
    while (total < msg.size()) { // size() returns the number of characters/bytes.

        // send(socket, pointer to bytes, number of bytes, flags)
        // c_str() gives a pointer to the string's character data.
        // + total moves that pointer past the bytes already sent.
        // msg.size() - total is the remaining byte count; 0 means no special flags.
        // n is the actual number of bytes accepted, or SOCKET_ERROR on failure.
        int n = send(sock, msg.c_str() + total,
                     msg.size() - total, 0);

        if (n <= 0) // No forward progress or an error: stop.
            return false; // Exit this function and report failure.

        total += n; // Equivalent to total = total + n.
    }

    return true; // All bytes have been accepted by TCP, not necessarily read by peer yet.
}

// ============================================================
// 2. RECEIVE COMPLETE MESSAGE
// ============================================================
// Returns a string. sock is the connected socket from which to read.
// TCP is a byte stream: one recv() need not return the entire message.
string receiveText(SOCKET sock) {

    char buffer[1024]; // Temporary array with space for 1024 bytes.
    string msg; // Initially empty; accumulates all received bytes.
    int n; // Stores the return value of recv().

    while (true) { // Repeat indefinitely until break is executed.

        // recv(socket, destination buffer, buffer capacity, flags)
        // sizeof(buffer) gives 1024 bytes; 0 means default behavior.
        // Positive n: bytes received. Zero: peer finished sending.
        // SOCKET_ERROR (-1): socket error.
        n = recv(sock, buffer, sizeof(buffer), 0);

        if (n <= 0) // Stop when peer finishes sending or an error occurs.
            break; // Exit only the loop, not the function.

        msg.append(buffer, n); // Append exactly n bytes; no null terminator needed.
    }

    if (n == SOCKET_ERROR) // == compares two values; it does not assign.
        return ""; // Empty string indicates failure here.

    return msg; // Return all accumulated bytes to the caller.
}

// ============================================================
// 3. CALCULATOR: PARSE AND CALCULATE REQUEST
// ============================================================
// request: complete expression, e.g. "arith 10 + 20" or "trig sin 30".
// Return value: result string or an error message.
string calculate(string request) {

    stringstream ss(request); // Treat request like an input stream (similar to cin).

    string mode, op; // mode = arith/trig; op = operator or function name.
    double a, b, result; // double supports fractional numbers with floating precision.

    ss >> mode; // >> extracts the first whitespace-separated word.

    // Arithmetic calculator
    if (mode == "arith") {

        // Extract first number, operator, second number in that order.
        // For "arith 10 + 20": a=10, op="+", b=20.
        // ! means NOT. A failed extraction makes this condition true.
        if (!(ss >> a >> op >> b))
            return "Invalid expression";

        // || means OR; && means AND. Reject division or remainder by zero.
        if ((op == "/" || op == "%") && b == 0)
            return "Error: Division by zero";

        if (op == "+") // Addition.
            result = a + b;

        else if (op == "-") // Subtraction.
            result = a - b;

        else if (op == "*") // Multiplication.
            result = a * b;

        else if (op == "/") // Floating-point division.
            result = a / b;

        else if (op == "%") // Floating-point remainder; % itself needs integers in C++.
            result = fmod(a, b); // fmod(dividend, divisor), e.g. fmod(17,5)=2.

        else if (op == "^") // Here ^ is a request symbol for exponentiation.
            result = pow(a, b); // pow(base, exponent), e.g. pow(2,3)=8.
            // C++ operator ^ itself is bitwise XOR, NOT exponentiation.

        else // No supported arithmetic operator matched.
            return "Invalid operator";
    }

    // Trigonometric calculator
    else if (mode == "trig") {

        if (!(ss >> op >> a)) // Read function name and angle, e.g. sin and 30.
            return "Invalid expression";

        double rad = a * PI / 180; // Convert degrees to radians (30 degrees = pi/6).

        double s = sin(rad); // sin() takes an angle in radians.
        double c = cos(rad); // cos() also takes radians, not degrees.

        // tan = sin/cos and sec = 1/cos; denominator cannot be zero.
        // fabs() gives absolute value; 1e-10 means 0.0000000001.
        // Use a small tolerance because cos(90 degrees) may not be exactly zero.
        if ((op == "tan" || op == "sec") &&
            fabs(c) < 1e-10)
            return "Undefined result";

        // cot = cos/sin and csc = 1/sin; reject near-zero sine.
        if ((op == "cot" || op == "csc") &&
            fabs(s) < 1e-10)
            return "Undefined result";

        if (op == "sin") // Sine.
            result = s;

        else if (op == "cos") // Cosine.
            result = c;

        else if (op == "tan") // Tangent = sine / cosine.
            result = s / c;

        else if (op == "sec") // Secant = reciprocal of cosine.
            result = 1 / c;

        else if (op == "csc") // Cosecant = reciprocal of sine.
            result = 1 / s;

        else if (op == "cot") // Cotangent = cosine / sine.
            result = c / s;

        else // Function name not recognized.
            return "Invalid function";
    }
    else { // Neither arithmetic nor trigonometric mode.
        return "Invalid mode";
    }

    if (!isfinite(result)) // Reject infinity and NaN (not a number), e.g. invalid pow().
        return "Undefined result";

    if (fabs(result) < 1e-12) // 1e-12 is 0.000000000001.
        result = 0; // Treat very small values as zero to reduce rounding artifacts.

    return "Result: " + to_string(result); // Convert number to string, typically 6 decimals.
}

// ============================================================
// 4. SERVER FUNCTION
// ============================================================
// void: does not return a value.
// sock: listening socket; address: local IPv4 address and port structure.
void server(SOCKET sock, sockaddr_in address) {

    // bind(socket, pointer to local address, size of address structure).
    // &address obtains its memory address; (sockaddr*) casts to required pointer type.
    if (bind(sock, (sockaddr*)&address,
             sizeof(address)) == SOCKET_ERROR) {

        cout << "Bind failed\n"; // << inserts text into cout; \n starts a new line.
        return; // Leave this void function.
    }

    if (listen(sock, 5) == SOCKET_ERROR) { // 5 is requested pending-connection backlog.
        cout << "Listen failed\n";
        return;
    }

    cout << "Calculator server started\n";

    while (true) { // Keep serving clients one at a time.

        // accept(listening socket, peer address pointer, address length pointer).
        // NULL, NULL: peer address information is not needed.
        // Returns a NEW connected socket; original sock keeps listening.
        SOCKET client = accept(sock, NULL, NULL);

        if (client == INVALID_SOCKET) { // accept() failed.
            cout << "Accept failed\n";
            break; // Stop server loop.
        }

        string request = receiveText(client); // Read until client finishes sending.

        cout << "Request: " << request << endl; // endl adds newline and flushes output.

        string result = calculate(request); // Call calculator using received expression.

        cout << result << endl;

        if (!sendText(client, result)) // Send result; ! checks for false.
            cout << "Sending failed\n";

        shutdown(client, SD_SEND); // End server's sending direction; peer sees EOF after data.
        closesocket(client); // Release this client connection, not the listening socket.
    }
}

// ============================================================
// 5. CLIENT FUNCTION
// ============================================================
// sock: client TCP socket; address: destination server IP and port.
// request: expression string to be sent to server.
void client(SOCKET sock, sockaddr_in address,
            string request) {

    // connect(socket, server address pointer, address size): TCP handshake.
    if (connect(sock, (sockaddr*)&address,
                sizeof(address)) == SOCKET_ERROR) {

        cout << "Connection failed\n";
        return;
    }

    if (!sendText(sock, request)) { // Send every byte of the expression.
        cout << "Sending failed\n";
        return;
    }

    // Finish sending request but keep receiving enabled (TCP half-close).
    // Without this, server receiveText() could wait forever for more request bytes.
    if (shutdown(sock, SD_SEND) == SOCKET_ERROR) {
        cout << "Shutdown failed\n";
        return;
    }

    string result = receiveText(sock); // Receive result until server finishes sending.

    if (result.empty()) // empty() returns true if string has no characters.
        cout << "No response received\n";
    else
        cout << result << endl; // Display result returned by server.
}

// ============================================================
// 6. MAIN FUNCTION: PROGRAM ENTRY POINT
// ============================================================
// argc: number of command-line arguments including executable name.
// argv: array of pointers to null-terminated argument strings.
// Example: .\11.exe arith 10 + 20
// argc=5; argv[0]=executable, argv[1]=arith, argv[2]=10,
// argv[3]=+, argv[4]=20. Array indexing begins at zero.
int main(int argc, char* argv[]) {

    if (argc < 2) { // No mode provided: show usage.
        cout << "calc.exe server\n";
        cout << "calc.exe arith 10 + 20\n";
        cout << "calc.exe trig sin 30\n";
        return 1; // Nonzero exit code indicates failure.
    }

    string mode = argv[1]; // Copy first user argument into a C++ string.

    // Initialize Winsock (Windows Sockets API).
    WSADATA wsa; // Structure that receives Winsock implementation information.

    // MAKEWORD(2,2) requests Winsock version 2.2.
    // &wsa passes its address so WSAStartup can fill it. Zero indicates success.
    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) {
        cout << "Winsock initialization failed\n";
        return 1;
    }

    // socket(address family, socket type, protocol).
    // AF_INET = IPv4; SOCK_STREAM = reliable byte stream; 0 selects default TCP.
    // SOCKET is the Windows socket handle type.
    SOCKET sock = socket(AF_INET, SOCK_STREAM, 0);

    if (sock == INVALID_SOCKET) { // Socket could not be created.
        cout << "Socket creation failed\n";
        WSACleanup(); // Release Winsock initialization resources.
        return 1;
    }

    sockaddr_in address = {}; // IPv4 socket address structure; zero-initialize all fields.

    address.sin_family = AF_INET; // Address family is IPv4.
    address.sin_port = htons(PORT); // Host TO Network Short: convert port byte order.
    address.sin_addr.s_addr = inet_addr("127.0.0.1"); // Loopback: same computer.

    // Server mode
    if (mode == "server") {

        address.sin_addr.s_addr = INADDR_ANY; // Bind to all local IPv4 interfaces.

        server(sock, address); // Pass socket and address as arguments.
    }

    // Client mode: arithmetic needs 5 arguments; trigonometry needs 4.
    else if ((mode == "arith" && argc == 5) ||
             (mode == "trig" && argc == 4)) {

        string request = mode; // Start expression with mode, e.g. "arith".

        for (int i = 2; i < argc; i++) { // Visit remaining arguments; i++ adds one.
            request += " "; // Insert a space between words.
            request += argv[i]; // Append the next command-line argument.
        }
        // Example final request: "arith 10 + 20".

        client(sock, address, request); // Connect, send expression, receive result.
    }
    else {
        cout << "Invalid command\n";
    }

    closesocket(sock); // Release main socket handle.
    WSACleanup(); // Balance successful WSAStartup call.

    return 0; // Normal program termination (original code also uses this after some errors).
}

/*
============================================================
 PRACTICAL EXECUTION - WINDOWS POWERSHELL
============================================================
1. cd D:\cn_exam_practical\9_th
2. g++ -std=c++14 11.cpp -o 11.exe -lws2_32
   -std=c++14 selects C++14; -o names output; -lws2_32 links Winsock.
3. Open Wireshark, select Adapter for loopback traffic capture,
   start capture, and apply display filter: tcp.port == 5006
4. Terminal 1: .\11.exe server
5. Terminal 2 (run each command separately):
   .\11.exe arith 10 + 20
   .\11.exe arith 50 - 20
   .\11.exe arith 10 "*" 5
   .\11.exe arith 100 / 5
   .\11.exe arith 17 "%" 5
   .\11.exe arith 2 "^" 3
   .\11.exe arith 10 / 0
   .\11.exe trig sin 30
   .\11.exe trig cos 60
   .\11.exe trig tan 45
   .\11.exe trig sec 60
   .\11.exe trig csc 30
   .\11.exe trig cot 45
   .\11.exe trig tan 90
6. Inspect SYN, SYN-ACK, ACK, request, response and FIN/ACK packets.
   Right-click a packet -> Follow -> TCP Stream.
7. Save capture as calculator_capture.pcapng; stop server with Ctrl+C.

============================================================
 DRY RUN 1: ARITHMETIC
============================================================
Command: .\11.exe arith 10 + 20
argc=5, mode="arith". main joins arguments into "arith 10 + 20".
Client connects to 127.0.0.1:5006, sends request, then half-closes.
Server reads all request bytes. calculate() extracts mode, a=10,
op="+", b=20. result=30. Server sends "Result: 30.000000".
Client reads response and displays it.

 DRY RUN 2: TRIGONOMETRY
Command: .\11.exe trig sin 30
argc=4, request="trig sin 30". Server extracts op="sin", a=30.
rad=30*pi/180=pi/6. sin(pi/6)=0.5.
Expected result: Result: 0.500000

 DRY RUN 3: ERROR HANDLING
arith 10 / 0 -> Error: Division by zero
trig tan 90 -> Undefined result (cosine is approximately zero).

============================================================
 QUICK VIVA QUESTIONS AND ANSWERS
============================================================
1. What is TCP? Reliable, ordered, connection-oriented byte stream.
2. What is a socket? An endpoint for network communication.
3. Which port is used? TCP 5006.
4. What is loopback? 127.0.0.1, communication on the same PC.
5. What is stringstream? A stream that extracts values from a string.
6. Why double? To represent fractional numbers and results.
7. Why radians? C++ trigonometric functions expect radians.
8. What is pi? Ratio of circumference to diameter; acos(-1.0).
9. Why fmod? Computes floating-point remainder.
10. Why pow? Calculates exponentiation; ^ in C++ is XOR.
11. What is fabs? Floating-point absolute value.
12. Why tolerance? Floating-point calculations may not give exact zero.
13. What is isfinite? Checks whether a number is neither infinity nor NaN.
14. Why sendText loop? send() may accept only part of the message.
15. Why receiveText loop? TCP does not preserve message boundaries.
16. What does recv return zero mean? Peer has finished sending orderly.
17. Why shutdown SD_SEND? Signal end of request while still receiving.
18. shutdown vs closesocket? Disable communication direction vs release handle.
19. bind vs connect? Assign local address vs connect to remote endpoint.
20. listen vs accept? Prepare connection queue vs obtain connected socket.
21. What are argc and argv? Argument count and argument strings.
22. Why htons? Convert host port number to network byte order.
23. Why SOCK_STREAM? Select TCP byte-stream communication.
24. Is server multithreaded? No, it serves one client at a time.
25. Where is calculation done? Server, not client.

LIMITATIONS (original logic preserved):
- Designed for classroom use; no application-level request size limit or timeout.
- receiveText returns empty string both on failure and empty message.
- calculate checks required tokens but does not reject extra trailing tokens.
- Small nonzero results below 1e-12 are deliberately rounded to zero.
- Server binds all local interfaces; client defaults to loopback.
- Some socket errors are reported without nonzero main exit status.
- Windows Winsock execution has not been tested in this environment.

============================================================
 ALGORITHMS (AT THE END)
============================================================
A. MAIN ALGORITHM
1. Read command-line arguments and check that a mode exists.
2. Initialize Winsock 2.2 and create an IPv4 TCP socket.
3. Set port 5006 and loopback address.
4. If server mode, bind to all interfaces and call server().
5. Otherwise validate mode and argument count, join arguments into
   a request string, and call client().
6. Close socket, clean up Winsock and stop.

B. SERVER ALGORITHM
1. Bind listening socket to address and port.
2. Listen for incoming connections.
3. Accept a client connection.
4. Receive complete expression until client finishes sending.
5. Call calculate() to compute result or error message.
6. Send response, shut down sending and close client socket.
7. Repeat from step 3 until accept fails or server is stopped.

C. CLIENT ALGORITHM
1. Connect to server IP and port.
2. Send full request using sendText().
3. Shut down sending direction using SD_SEND.
4. Receive complete result using receiveText().
5. Display result or no-response message; return to main for cleanup.

D. CALCULATE ALGORITHM
1. Create a stringstream from request and extract mode.
2. If arithmetic, extract a, operator, b and validate them.
3. Check for zero divisor; perform selected arithmetic operation.
4. If trigonometric, extract function and angle in degrees.
5. Convert to radians and compute sine and cosine.
6. Reject near-zero denominators and perform selected function.
7. Reject invalid mode/operator/function or nonfinite result.
8. Normalize very small result to zero, convert to string and return.

E. SENDTEXT ALGORITHM
1. Set total to zero.
2. While total is less than message length, send remaining bytes.
3. If send fails or makes no progress, return false.
4. Add sent byte count to total and repeat.
5. Return true when all bytes are accepted.

F. RECEIVETEXT ALGORITHM
1. Create temporary buffer and empty message string.
2. Receive up to 1024 bytes.
3. If positive byte count, append exactly that many bytes and repeat.
4. If socket error, return empty string.
5. If zero, return accumulated message.
============================================================
*/
