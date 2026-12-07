/*
 PRACTICAL 16 - DNS LOOKUP (VIVA AND PRACTICAL NOTES)
 DNS = Domain Name System. Forward lookup resolves a name to an IP.
 Reverse lookup resolves an IP to a hostname, usually using a PTR record.
 This program uses IPv4 only and displays the first forward lookup result.
 Original program logic is preserved; comments explain each statement.
*/

#include <iostream>     // cin, cout and endl for console input/output.
#include <string>       // string class for storing text.
#include <winsock2.h>   // Windows networking types and initialization functions.
#include <ws2tcpip.h>   // Address conversion and name resolution functions.
using namespace std;    // Allows cout and string instead of std::cout, std::string.

// ---------------- FORWARD LOOKUP ----------------
// void: this function does not return a value.
// string domain: parameter containing the domain name (a copy of the argument).
// Example call: forwardLookup("dns.google");
void forwardLookup(string domain) {

    addrinfo hints = {};  // Structure specifying the desired lookup settings.
                         // {} initializes all members to zero/null.
    addrinfo* result;     // Pointer that will receive the address of a result list.
                         // * in a declaration means pointer (stores an address).

    hints.ai_family = AF_INET; // Request IPv4 addresses only.
                              // Dot (.) accesses a structure member.

    // getaddrinfo resolves a hostname and returns a linked list of results.
    // Argument 1: domain.c_str() - pointer to null-terminated domain text.
    // Argument 2: NULL - no service name or port is requested.
    // Argument 3: &hints - address of the lookup settings structure.
    // Argument 4: &result - address of the pointer, so the function can set it.
    // Return value: 0 means success; nonzero means resolution failed.
    if (getaddrinfo(domain.c_str(), NULL,
                    &hints, &result) != 0) {

        cout << "Domain not found\n"; // Print error (could also be a resolver failure).
        return;                       // Exit this void function immediately.
    }

    // result->ai_addr points to the first result's socket address.
    // -> accesses a structure member through a pointer.
    // (sockaddr_in*) casts the generic address pointer to an IPv4 address pointer.
    // Safe here because hints.ai_family requested AF_INET.
    sockaddr_in* addr = (sockaddr_in*)result->ai_addr;

    // sin_addr is the IPv4 address member (in network byte order).
    // inet_ntoa converts it to dotted-decimal text, e.g. "8.8.8.8".
    cout << "IP Address: "
         << inet_ntoa(addr->sin_addr) << endl; // endl prints newline and flushes output.

    freeaddrinfo(result); // Release the whole result list allocated by getaddrinfo.
                         // Do not use addr or result after freeing it.
}

// ---------------- REVERSE LOOKUP ----------------
// string ip: parameter containing an IPv4 address as text.
// Example call: reverseLookup("8.8.8.8");
void reverseLookup(string ip) {

    sockaddr_in address = {}; // IPv4 socket address structure, initially zeroed.
                              // Contains family, port and IPv4 address.

    address.sin_family = AF_INET; // Specify IPv4; port remains zero (not needed).

    // inet_pton converts printable IP text into binary network address format.
    // Argument 1: AF_INET - IPv4 address family.
    // Argument 2: ip.c_str() - input IP text.
    // Argument 3: &address.sin_addr - destination memory for converted address.
    // Returns 1 on success, 0 for invalid text, -1 for an unsupported family.
    if (inet_pton(AF_INET, ip.c_str(),
                  &address.sin_addr) != 1) {

        cout << "Invalid IP address\n";
        return; // Stop without performing a reverse lookup.
    }

    char hostname[NI_MAXHOST]; // Character array to store the resolved hostname.
                              // NI_MAXHOST is a networking header constant.

    // getnameinfo converts a socket address into a hostname/service name.
    // Argument 1: (sockaddr*)&address - generic pointer to the IPv4 structure.
    // Argument 2: sizeof(address) - size of that structure in bytes.
    // Argument 3: hostname - output buffer for the hostname.
    // Argument 4: sizeof(hostname) - capacity of the output buffer in bytes.
    // Argument 5: NULL - no service name output buffer needed.
    // Argument 6: 0 - service buffer length (none requested).
    // Argument 7: NI_NAMEREQD - require a hostname; do not fall back to numeric IP.
    // Return value: 0 means success; nonzero means lookup failed.
    if (getnameinfo((sockaddr*)&address,
                    sizeof(address),
                    hostname, sizeof(hostname),
                    NULL, 0, NI_NAMEREQD) != 0) {

        cout << "Hostname not found\n";
        return; // Exit if no hostname could be resolved.
    }

    cout << "Domain Name: " << hostname << endl; // Print resolved hostname.
}

// ---------------- MAIN FUNCTION ----------------
// int main(): entry point; returns an integer status to the operating system.
// No argc/argv needed because the program uses an interactive menu.
int main() {

    WSADATA wsa; // Structure that receives information about the Winsock library.

    // WSAStartup initializes Windows networking before using its functions.
    // MAKEWORD(2, 2) requests Winsock version 2.2 (low/high byte).
    // &wsa passes the address of the structure to receive initialization details.
    // A return value of 0 indicates successful initialization.
    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) {
        cout << "Winsock initialization failed\n";
        return 1; // Nonzero exit status indicates failure.
    }

    int choice;   // Stores the integer menu option selected by the user.
    string input; // Stores a domain name or IP address entered by the user.

    while (true) { // Infinite menu loop until break is executed.

        cout << "\n===== DNS LOOKUP =====\n"; // \n inserts a newline.
        cout << "1. Domain to IP\n";          // Forward lookup option.
        cout << "2. IP to Domain\n";          // Reverse lookup option.
        cout << "3. Exit\n";                  // Exit option.
        cout << "Enter choice: ";             // Ask user to select an option.

        // >> extracts input from cin. ! tests whether the extraction failed.
        if (!(cin >> choice))
            break; // Stop loop on invalid integer input or end of input.

        if (choice == 1) { // == compares values; = assigns a value.

            cout << "Enter domain: ";
            cin >> input; // Read one whitespace-separated domain name.

            forwardLookup(input); // input is the argument passed to domain.
        }
        else if (choice == 2) { // Run only if previous condition was false.

            cout << "Enter IP address: ";
            cin >> input; // Read IPv4 address as a string, not as a number.

            reverseLookup(input); // input is the argument passed to ip.
        }
        else if (choice == 3) {

            break; // Exit the menu loop, then execute cleanup below.
        }
        else {

            cout << "Invalid choice\n"; // Integer other than 1, 2 or 3.
        }
    }

    WSACleanup(); // Release Winsock resources after successful initialization.

    return 0; // Successful program termination.
}

/*
==================== QUICK VIVA NOTES ====================

1. What is DNS?
   Domain Name System: a distributed naming system that resolves names
   and other DNS records. It avoids memorizing numerical IP addresses.

2. Forward vs reverse lookup?
   Forward: hostname -> IP (A record for IPv4, AAAA for IPv6).
   Reverse: IP -> hostname (typically PTR record).
   An IP may have no PTR record or may resolve to a different hostname
   from the name originally used for a forward lookup.

3. Why AF_INET? It selects IPv4. AF_INET6 selects IPv6.
4. addrinfo vs sockaddr_in?
   addrinfo contains resolution settings/results and linked-list pointers.
   sockaddr_in holds an IPv4 socket address (family, port, address).
5. Parameter vs argument?
   In forwardLookup(string domain), domain is a parameter.
   In forwardLookup(input), input is the argument.
6. Why &result? getaddrinfo must modify the caller's result pointer.
7. Why c_str()? Winsock APIs expect C-style null-terminated strings.
8. Why freeaddrinfo()? To release the dynamically allocated result list.
9. Why inet_pton()? Validates/converts IP text into binary address format.
10. Why inet_ntoa()? Converts binary IPv4 address into readable text.
11. Why NI_NAMEREQD? Require a hostname instead of returning the IP as text.
12. Why sizeof()? Gives the size of an object/type in bytes.
13. Why no socket(), bind(), send() or recv()?
    System resolver APIs handle name resolution; no manual socket needed.
14. DNS port? Conventional DNS uses UDP or TCP port 53. The system resolver
    may also use cache, hosts file, or other configured resolution methods.
    Therefore this program does not necessarily generate DNS packets.
15. Why WSAStartup and WSACleanup? Initialize and release Winsock resources.
16. Why only one IP printed? The code uses the first addrinfo result only.
17. Is inet_ntoa modern? It works for IPv4; inet_ntop is a newer alternative.
18. Is a network connection required? Uncached remote lookups usually need
    working name resolution; cached/local results may work without Internet.

==================== DRY RUN ====================

Forward example: choose 1, enter dns.google.
- input becomes "dns.google".
- forwardLookup(input) sets hints.ai_family to AF_INET.
- getaddrinfo returns a list on success.
- result->ai_addr points to its first socket address.
- inet_ntoa displays that IPv4 address (for example, 8.8.8.8).
- freeaddrinfo releases the result list; menu appears again.

Reverse example: choose 2, enter 8.8.8.8.
- inet_pton validates and converts the IP to binary.
- getnameinfo requests a hostname; typical result is dns.google.
- hostname is displayed; menu appears again.
- Actual results depend on resolver configuration and available records.

Invalid IP: choose 2, enter 999.999.999.999.
- inet_pton returns 0; program prints Invalid IP address and returns to menu.

==================== PRACTICAL EXECUTION ====================

1. Open PowerShell:
   cd D:\cn_exam_practical\12_th
2. Compile:
   g++ -std=c++14 16.cpp -o 16.exe -lws2_32
   (-std selects C++14; -o sets output name; -lws2_32 links Winsock.)
3. Execute: .\16.exe
4. Choice 1: dns.google or www.google.com
5. Choice 2: 8.8.8.8 or 1.1.1.1
6. Choice 2: 999.999.999.999 (invalid IP test).
7. Choice 3: Exit.
8. Optional verification:
   nslookup dns.google
   nslookup 8.8.8.8
   nslookup www.google.com
   nslookup 1.1.1.1
   Results may differ between lookup tools due to resolver settings/cache.

Limitations: IPv4 only, first forward result only, generic error messages.
The original input handling and program logic have been kept unchanged.

==================== ALGORITHMS ====================

MAIN ALGORITHM
1. Start.
2. Initialize Winsock version 2.2; terminate if initialization fails.
3. Display menu and read choice.
4. If choice is 1, read domain and call forwardLookup.
5. If choice is 2, read IP and call reverseLookup.
6. If choice is 3 or integer input fails, exit the loop.
7. Otherwise print invalid choice; repeat from step 3.
8. Release Winsock resources using WSACleanup.
9. Stop.

FORWARD LOOKUP ALGORITHM
1. Accept domain name as parameter.
2. Initialize hints and select IPv4 address family.
3. Call getaddrinfo to resolve the domain.
4. If resolution fails, display error and return.
5. Obtain the first IPv4 socket address from the result list.
6. Convert its binary IP to readable text using inet_ntoa.
7. Display IP address.
8. Release the result list using freeaddrinfo.
9. Return to main.

REVERSE LOOKUP ALGORITHM
1. Accept IP address string as parameter.
2. Initialize IPv4 socket address structure.
3. Convert and validate IP using inet_pton.
4. If invalid, display error and return.
5. Allocate hostname buffer.
6. Call getnameinfo with NI_NAMEREQD to resolve hostname.
7. If lookup fails, display error and return.
8. Display resolved hostname.
9. Return to main.
*/
