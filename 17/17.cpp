/* PRACTICAL 17 - PACKET ANALYZER
   Reads an existing classic PCAP file; does not capture live traffic.
   BYTE offsets start at zero. Packet fields use network byte order.
   A parameter is a variable in a function declaration; an argument is
   the actual value supplied when calling that function.
*/
#include <iostream> // cout, endl: console output
#include <fstream>  // ifstream: reading files
#include <iomanip>  // setw, setfill: output formatting
#include <vector>   // vector: dynamically sized array
#include <string>   // string: text storage
#include <cstdint>  // uint32_t: exactly 32-bit unsigned integer
using namespace std; // Use standard library names without std:: prefix

typedef unsigned char BYTE; // Create an alias for an unsigned byte (0-255)

// p: pointer to the first of two bytes in network (big-endian) order.
// Returns the combined unsigned 16-bit value.
unsigned int read16(BYTE* p) {
    // << shifts bits left; | combines bits using bitwise OR.
    // Example: 0x01, 0xBB -> 0x01BB = 443.
    return (p[0] << 8) | p[1];
}

// p: pointer to four bytes; returns their combined 32-bit value.
uint32_t read32(BYTE* p) {
    // Convert each byte to unsigned 32-bit before shifting.
    // Shift by 24, 16, 8 and 0 bits to place bytes in correct positions.
    return (uint32_t(p[0]) << 24) |
           (uint32_t(p[1]) << 16) |
           (uint32_t(p[2]) << 8) |
            uint32_t(p[3]);
}

// p: pointer to six MAC address bytes. void means no return value.
void printMAC(BYTE* p) {
    for (int i = 0; i < 6; i++) { // Visit each byte; i++ increments index
        if (i != 0) // != means not equal; no colon before first byte
            cout << ":";
        // hex: hexadecimal output; setw(2): minimum width of two digits.
        // setfill('0'): pad with zero; int() prints numeric byte, not character.
        cout << hex << setw(2) << setfill('0')
             << int(p[i]);
    }
    cout << dec << setfill(' ') << endl; // Restore decimal, space padding; newline
}

// p: pointer to four IPv4 address bytes.
void printIP(BYTE* p) {
    // Print each byte as decimal, separated by dots (e.g. 192.168.1.1).
    cout << int(p[0]) << "."
         << int(p[1]) << "."
         << int(p[2]) << "."
         << int(p[3]) << endl;
}

// p: pointer to TCP header; size: available bytes starting at p.
void analyzeTCP(BYTE* p, int size) {
    if (size < 20) { // Minimum TCP header is 20 bytes
        cout << "Invalid TCP header\n";
        return; // Leave this void function early
    }
    cout << "\n----- TCP HEADER -----\n";
    // p + n points n bytes beyond p. read16/read32 decode network order.
    cout << "Source Port: " << read16(p) << endl; // Bytes 0-1: sending port
    cout << "Destination Port: " << read16(p + 2) << endl; // Bytes 2-3
    cout << "Sequence Number: " << read32(p + 4) << endl; // Bytes 4-7: stream sequence
    cout << "Acknowledgment: " << read32(p + 8) << endl; // Bytes 8-11: next expected sequence (when ACK set)
    // Upper four bits of byte 12 give header length in 32-bit words.
    cout << "Header Length: " << (p[12] >> 4) * 4 << endl;
    cout << "Flags: ";
    // & is bitwise AND: isolates the specified bit. 0x means hexadecimal.
    if (p[13] & 0x20) cout << "URG "; // Urgent pointer significant
    if (p[13] & 0x10) cout << "ACK "; // Acknowledgment field significant
    if (p[13] & 0x08) cout << "PSH "; // Push indication
    if (p[13] & 0x04) cout << "RST "; // Reset connection
    if (p[13] & 0x02) cout << "SYN "; // Synchronize sequence numbers
    if (p[13] & 0x01) cout << "FIN "; // Sender finished sending
    cout << endl;
    cout << "Window Size: " << read16(p + 14) << endl; // Advertised receive window field
    cout << "Checksum: " << read16(p + 16) << endl; // Stored checksum, not verified
}

// p: pointer to UDP header; size: available bytes.
void analyzeUDP(BYTE* p, int size) {
    if (size < 8) { // UDP header is always eight bytes
        cout << "Invalid UDP header\n";
        return;
    }
    cout << "\n----- UDP HEADER -----\n";
    cout << "Source Port: " << read16(p) << endl; // Bytes 0-1
    cout << "Destination Port: " << read16(p + 2) << endl; // Bytes 2-3
    cout << "Length: " << read16(p + 4) << endl; // Header + payload length
    cout << "Checksum: " << read16(p + 6) << endl; // Stored checksum
}

// p: pointer to IPv4 header; size: available bytes after Ethernet header.
void analyzeIP(BYTE* p, int size) {
    if (size < 20) { // Minimum IPv4 header size
        cout << "Invalid IP header\n";
        return;
    }
    int version = p[0] >> 4; // Upper four bits: IP version
    int headerLength = (p[0] & 0x0F) * 4; // Lower four bits: IHL in words; convert to bytes
    int totalLength = read16(p + 2); // IPv4 header + payload length
    int protocol = p[9]; // 6 = TCP, 17 = UDP, 1 = ICMP
    // || means logical OR: reject if any condition is true.
    if (version != 4 || headerLength < 20 ||
        headerLength > size || totalLength < headerLength) {
        cout << "Invalid IP packet\n";
        return;
    }
    cout << "\n----- IP HEADER -----\n";
    cout << "Version: " << version << endl;
    cout << "Header Length: " << headerLength << endl;
    cout << "Total Length: " << totalLength << endl;
    cout << "Identification: " << read16(p + 4) << endl; // Fragment identification
    cout << "TTL: " << int(p[8]) << endl; // Time To Live; decremented by routers
    cout << "Protocol: " << protocol << endl;
    cout << "Checksum: " << read16(p + 10) << endl; // IPv4 header checksum field
    cout << "Source IP: ";
    printIP(p + 12); // Argument points to bytes 12-15
    cout << "Destination IP: ";
    printIP(p + 16); // Bytes 16-19
    // Low 13 bits of bytes 6-7 represent fragment offset.
    // Later fragments do not begin with a transport header.
    if (read16(p + 6) & 0x1FFF)
        return;
    if (totalLength < size) // Exclude extra bytes such as Ethernet padding
        size = totalLength;
    // Skip actual IPv4 header length (including any options).
    if (protocol == 6)
        analyzeTCP(p + headerLength, size - headerLength);
    else if (protocol == 17)
        analyzeUDP(p + headerLength, size - headerLength);
    // Other protocols (including ICMP) are not decoded further.
}

// p: pointer to Ethernet frame; size: captured frame length in bytes.
void analyzeEthernet(BYTE* p, int size) {
    if (size < 14) { // Ethernet II header has 14 bytes
        cout << "Invalid Ethernet header\n";
        return;
    }
    int type = read16(p + 12); // EtherType identifies payload protocol
    cout << "\n----- ETHERNET HEADER -----\n";
    cout << "Destination MAC: ";
    printMAC(p); // First six bytes
    cout << "Source MAC: ";
    printMAC(p + 6); // Next six bytes
    cout << "EtherType: 0x" << hex << type << dec << endl; // Restore decimal afterward
    cout << "Header Length: 14 bytes\n";
    if (type == 0x0800) // EtherType 0x0800 = IPv4
        analyzeIP(p + 14, size - 14); // Skip Ethernet header
}

// argc: number of command-line arguments including executable name.
// argv: array of C-style strings; argv[0] is executable, argv[1] is filename.
int main(int argc, char* argv[]) {
    string filename = "capture.pcap"; // Default input filename
    if (argc >= 2) // Optional filename supplied by user
        filename = argv[1];
    ifstream file(filename, ios::binary); // Read exact bytes, without text conversion
    if (!file) { // ! means logical NOT; check whether opening failed
        cout << "Cannot open file\n";
        return 1; // Nonzero exit code indicates failure
    }
    // Classic PCAP global header: 24 bytes, represented as six 32-bit words.
    uint32_t globalHeader[6];
    // read(pointer, byte count); cast to char* because read expects char*.
    if (!file.read((char*)globalHeader, 24)) {
        cout << "Invalid PCAP file\n";
        return 1;
    }
    // Magic values identify microsecond and nanosecond classic PCAP files.
    // Direct integer reads assume file byte order matches host byte order.
    // && means logical AND: reject if neither magic value matches.
    if (globalHeader[0] != 0xA1B2C3D4 &&
        globalHeader[0] != 0xA1B23C4D) {
        cout << "Unsupported PCAP format\n";
        return 1;
    }
    // Low 16 bits of final global-header word contain link-layer type.
    // 1 = Ethernet. Mask 0xFFFF retains only these bits.
    if ((globalHeader[5] & 0xFFFF) != 1) {
        cout << "Not an Ethernet capture\n";
        return 1;
    }
    uint32_t packetHeader[4]; // 16-byte per-packet header: time sec, fraction, captured length, original length
    int packetNumber = 0; // Counts successfully read records
    cout << "===== PACKET ANALYZER =====\n";
    // Read next record header; stop at EOF or failed read.
    while (file.read((char*)packetHeader, 16)) {
        uint32_t length = packetHeader[2]; // Number of captured frame bytes
        if (length == 0 || length > 16777216) { // Reject zero or >16 MiB allocation
            cout << "Invalid packet length\n";
            break; // Exit nearest loop
        }
        vector<BYTE> packet(length); // Allocate length bytes dynamically
        // data() returns pointer to contiguous vector storage.
        if (!file.read((char*)packet.data(), length)) {
            cout << "Incomplete packet\n";
            break;
        }
        packetNumber++; // Count this record
        cout << "\n============================\n";
        cout << "Packet Number: " << packetNumber << endl;
        cout << "Captured Length: " << length << endl;
        cout << "Original Length: " << packetHeader[3] << endl; // Frame length before capture truncation
        analyzeEthernet(packet.data(), length); // Pass frame pointer and captured byte count
    }
    cout << "\nTotal Packets: " << packetNumber << endl;
    file.close(); // Release file handle
    return 0; // Successful program exit
}

/*
PRACTICAL STEPS (Windows PowerShell)
1. cd D:\cn_exam_practical\13_th
2. g++ -std=c++14 17.cpp -o 17.exe
3. Start Wireshark on active Ethernet or compatible Wi-Fi adapter.
4. Generate traffic:
   ping 8.8.8.8
   curl.exe -4 --http1.1 https://example.com
   nslookup example.com 8.8.8.8
5. Filter: eth && ip && (tcp || udp || icmp)
6. Stop capture. Export specified packets -> Displayed packets.
   Save as capture.pcap (classic PCAP, not PCAPNG).
7. .\17.exe capture.pcap
8. Optional: .\17.exe capture.pcap | Tee-Object analysis.txt
9. Compare fields with Wireshark. For TCP sequence and ACK numbers,
   disable relative sequence numbers in Wireshark or inspect raw values.

VIVA QUICK REVISION
Q: What is PCAP? A: A file format containing captured packets and metadata.
Q: Why no Winsock? A: This is offline file analysis, not socket communication.
Q: What is network byte order? A: Big-endian, most significant byte first.
Q: Why shift and OR? A: Combine separate bytes into one numeric field.
Q: What is a pointer? A: A variable holding a memory address.
Q: What is p + 14? A: Pointer to the byte 14 positions after p.
Q: Why use vector? A: Captured packet sizes vary, so allocate dynamically.
Q: Minimum header sizes? A: Ethernet II 14, IPv4 20, TCP 20, UDP 8 bytes.
Q: MAC vs IP? A: MAC is link-layer addressing, IP is network-layer addressing.
Q: Port? A: Transport-layer identifier for an application endpoint.
Q: EtherType vs protocol? A: EtherType identifies Ethernet payload; IP protocol identifies IP payload.
Q: TTL? A: Limits IPv4 packet lifetime through routers.
Q: Captured vs original length? A: Stored bytes vs original frame size.
Q: Does this verify checksums? A: No, it only displays checksum fields.
Q: Does it support IPv6? A: No, only IPv4 transport parsing.
Q: Does it decode ICMP? A: It displays its Ethernet/IP fields only.
Q: Why use ios::binary? A: Preserve raw bytes without text translation.
Q: Why use uint32_t? A: Exact 32-bit unsigned representation.

DRY RUN
Ethernet frame with EtherType bytes 08 00 -> 0x0800 -> IPv4.
First IPv4 byte 0x45 = binary 01000101.
0x45 >> 4 = 4 (version); 0x45 & 0x0F = 5 (IHL).
Header length = 5 * 4 = 20 bytes.
Protocol 6 -> TCP starts at frame offset 14 + 20 = 34.
TCP destination port bytes 01 BB -> (1 << 8) | 187 = 443.
TCP flags byte 0x12 -> SYN and ACK bits set.
For protocol 17 the same IP payload offset instead points to UDP.

LIMITATIONS OF ORIGINAL PROGRAM
Supports classic PCAP matching host byte order, Ethernet II and IPv4.
Does not decode PCAPNG, VLAN-tagged frames, IPv6, raw Wi-Fi or loopback
link types, or reassemble fragments. Does not verify checksums or fully
validate TCP data offset and UDP length. A partial final record header
can end the loop without a specific error. Use trusted capture files.

====================== ALGORITHMS ======================
1. MAIN
   1. Select default filename or command-line filename.
   2. Open binary file and read 24-byte global header.
   3. Validate magic and Ethernet link type.
   4. Read each 16-byte packet header and validate captured length.
   5. Allocate vector and read captured bytes.
   6. Print record information and call analyzeEthernet.
   7. Repeat until read fails or invalid record occurs.
   8. Print packet count and close file.
2. READ16 / READ32
   1. Read consecutive bytes from supplied pointer.
   2. Shift bytes into appropriate positions.
   3. Combine with bitwise OR and return value.
3. PRINTMAC / PRINTIP
   1. Read six MAC bytes or four IPv4 bytes.
   2. Print hexadecimal pairs separated by colons for MAC.
   3. Print decimal values separated by dots for IPv4.
4. ANALYZE ETHERNET
   1. Validate minimum 14-byte header.
   2. Extract MAC addresses and EtherType.
   3. If IPv4, skip 14 bytes and call analyzeIP.
5. ANALYZE IP
   1. Validate minimum header, version, IHL and total length.
   2. Extract IP fields and addresses.
   3. Skip transport analysis for non-initial fragments.
   4. Limit available bytes to IP total length.
   5. Skip IP header and call TCP or UDP analyzer by protocol number.
6. ANALYZE TCP
   1. Check minimum 20 bytes.
   2. Extract ports, sequence, acknowledgment and header length.
   3. Test flag bits using AND masks.
   4. Print window and checksum.
7. ANALYZE UDP
   1. Check minimum eight bytes.
   2. Extract and print ports, length and checksum.
====================== END =============================
*/
