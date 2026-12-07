/*
    PRACTICAL 1 - LINE CODING SCHEMES
    Aim: Convert binary data into digital signal levels and display them.

    BASIC CONCEPTS
    Line coding: Representing binary bits using electrical signal levels.
    NRZ: Non-Return-to-Zero (no mandatory return to zero within a bit).
    AMI: Alternate Mark Inversion (successive 1s alternate polarity).

    Signal levels used in this program:
         1 = +V (positive voltage)
         0 =  0 (zero voltage)
        -1 = -V (negative voltage)

    Each bit is represented by TWO samples:
        a = first half of the bit, b = second half of the bit.
    This allows Manchester encoding to represent a mid-bit transition.
    Example: a = 1, b = -1 represents a high-to-low transition.
*/

#include <iostream>  // Provides cin, cout and endl for input/output.
#include <vector>    // Provides vector: a dynamically sized array.
#include <string>    // Provides string: a sequence of characters.
using namespace std; // Allows cout instead of std::cout, etc.

string bits; // Global variable: accessible to all functions below.
             // Stores binary input as text, e.g. "1010".
             // Using string preserves leading zeros, e.g. "0010".

// Array of strings: index matches the menu choice (0 to 6).
// [] without a size lets the compiler count the elements.
string names[] = {
    "Exit",                    // names[0]
    "Unipolar NRZ",            // names[1]
    "Polar NRZ",               // names[2]
    "NRZ Inverted",            // names[3]
    "Bipolar AMI",             // names[4]
    "Manchester",              // names[5]
    "Differential Manchester"  // names[6]
};

// ============================================================
// FUNCTION 1: ENCODE BINARY DATA
// ============================================================
// vector<int> = return type: a vector containing integer levels.
// encode = function name.
// int choice = parameter that selects the encoding scheme.
// Example: encode(3);  Here 3 is an argument passed to choice.
// Parameter: variable in a function definition.
// Argument: actual value supplied during a function call.
vector<int> encode(int choice) {

    vector<int> signal; // Empty vector; grows as levels are added.

    int level = -1; // Previous/current signal level, initially negative.

    if (choice == 6) // == compares two values; = assigns a value.
        level = 1;   // Differential Manchester starts at +V here.

    int a, b; // First-half and second-half signal levels of one bit.

    // Range-based for loop: visits each character in bits, in order.
    // char bit stores one character at a time, e.g. '1' or '0'.
    // '1' is a character; 1 is an integer. They are different.
    for (char bit : bits) {

        // switch selects the case matching the value of choice.
        switch (choice) {

            case 1: // UNIPOLAR NRZ: 1 -> +V, 0 -> zero.

                if (bit == '1') // Is the current bit a character '1'?
                    a = 1;      // First half is positive voltage.
                else            // Otherwise the valid bit is '0'.
                    a = 0;      // First half is zero voltage.

                b = a; // Both halves have the same voltage (NRZ).
                break; // Exit switch, NOT the surrounding for loop.

            case 2: // POLAR NRZ: 1 -> +V, 0 -> -V.

                if (bit == '1') // Check the current binary bit.
                    a = 1;      // Represent 1 with positive voltage.
                else
                    a = -1;     // Represent 0 with negative voltage.

                b = a; // No transition within the bit.
                break; // Finish this case.

            case 3: // NRZ INVERTED (NRZ-I).
                    // 1 -> change level; 0 -> keep previous level.

                if (bit == '1')
                    level = -level; // Negation flips +1 to -1 or vice versa.

                a = level; // First half uses the current level.
                b = level; // Second half keeps the same level.
                break;

            case 4: // BIPOLAR AMI.
                    // 0 -> zero; successive 1s -> +V, -V, +V, ...

                if (bit == '1') {
                    level = -level; // Alternate polarity for every 1.
                    a = level;     // Use the new polarity.
                }
                else {
                    a = 0; // Zero bit does not change remembered polarity.
                }

                b = a; // Entire bit has the same voltage.
                break;

            case 5: // MANCHESTER (convention used in this program).
                    // 0 -> high to low; 1 -> low to high.

                if (bit == '0')
                    a = 1;  // First half of 0 is +V.
                else
                    a = -1; // First half of 1 is -V.

                b = -a; // Opposite level ensures a mid-bit transition.
                break;

            case 6: // DIFFERENTIAL MANCHESTER.
                    // 0 -> transition at beginning of bit.
                    // 1 -> no transition at beginning of bit.
                    // Both bits ALWAYS have a mid-bit transition.

                if (bit == '0')
                    level = -level; // Flip previous ending level for 0.

                a = level;  // First-half level after beginning decision.
                b = -level; // Flip at middle of bit (for both 0 and 1).
                level = b;  // Remember ending level for the next bit.
                break;
        } // End switch. main() only calls this with choices 1 to 6.

        signal.push_back(a); // push_back(value): append value to vector.
        signal.push_back(b); // Append second half after first half.
    } // Repeat for every input bit. N bits produce 2*N samples.

    return signal; // Send the completed vector back to the caller.
}

// ============================================================
// FUNCTION 2: DISPLAY ENCODED SIGNAL
// ============================================================
// void = this function does not return a value.
// int choice = encoding scheme parameter, e.g. show(5) for Manchester.
void show(int choice) {

    vector<int> signal = encode(choice); // Call encode and save its result.
    // Here choice is the argument passed to encode().

    // << inserts values into the output stream (cout).
    // \n creates a newline; endl creates a newline and flushes output.
    cout << "\n=== " << names[choice] << " ===\n"; // Print scheme name.
    cout << "Data: " << bits << endl; // Print original binary data.

    cout << "Levels: "; // Heading for encoded levels.

    // Standard for loop: initialize i=0; check condition; increment i.
    // signal.size() returns number of elements in the vector.
    // i++ increases i by 1 after each iteration.
    for (int i = 0; i < signal.size(); i++) {

        if (signal[i] == 1) // [] accesses an element by its index.
            cout << "+";   // Print positive voltage symbol.
        else if (signal[i] == -1)
            cout << "-";   // Print negative voltage symbol.
        else
            cout << "0";   // Print zero voltage symbol.

        // % is the remainder (modulo) operator.
        // Odd indices (1,3,5,...) end each pair of half-bit samples.
        if (i % 2 == 1)
            cout << " "; // Separate the samples belonging to each bit.
    }

    // Display binary bits above the waveform.
    cout << "\n\n     "; // Two newlines and five spaces for alignment.

    for (char bit : bits) // Read each character from original data.
        cout << bit << "       "; // One character + seven spaces = 8 columns.

    cout << endl; // Move to first waveform row.

    // Display waveform using three rows: +1, 0 and -1.
    // row-- decreases row by 1; >= means greater than or equal to.
    for (int row = 1; row >= -1; row--) {

        if (row == 1)
            cout << "+V | "; // Label for positive voltage row.
        else if (row == 0)
            cout << " 0 | "; // Label for zero voltage row.
        else
            cout << "-V | "; // Label for negative voltage row.

        // Nested range-based loop: scan all samples for each row.
        // int value contains the current sample (1, 0 or -1).
        for (int value : signal) {

            if (value == row) // Does this sample belong to this row?
                cout << "----"; // Draw a horizontal line for this half-bit.
            else
                cout << "    "; // Leave four blank spaces otherwise.
        }

        cout << endl; // Finish this voltage row before printing the next.
    }
    // Note: This is a simple text waveform; vertical edges are not drawn.
}

// ============================================================
// FUNCTION 3: READ AND VALIDATE BINARY DATA
// ============================================================
// bool = Boolean return type (true or false).
// Empty parentheses () mean this function takes no parameters.
bool readData() {

    while (true) { // Repeat indefinitely until a return is executed.

        cout << "Enter binary data: "; // Ask user for binary input.

        // >> extracts input from cin into bits (one whitespace-separated word).
        // ! means logical NOT; !(cin >> bits) is true if input fails.
        if (!(cin >> bits))
            return false; // Tell caller that input could not be read.

        // find_first_not_of("01") searches for the first character
        // other than '0' or '1'. "01" is the allowed character set.
        // string::npos is a special value meaning "not found".
        // :: is the scope resolution operator (npos belongs to string).
        if (bits.find_first_not_of("01") == string::npos)
            return true; // No invalid character: input is valid.

        cout << "Invalid binary data\n"; // Reject invalid input and repeat.
    }
}

// ============================================================
// FUNCTION 4: MAIN - ENTRY POINT OF THE PROGRAM
// ============================================================
int main() { // int return type represents the program's exit status.

    int choice; // Stores the menu option entered by the user.

    if (!readData()) // Call readData(); ! changes false to true.
        return 1;    // Exit with a nonzero status if input fails.

    while (true) { // Keep displaying the menu until the user exits.

        cout << "\n===== LINE CODING MENU =====\n";

        for (int i = 1; i <= 6; i++) // Print options 1 through 6.
            cout << i << ". " << names[i] << endl; // Index selects name.

        cout << "7. Enter new data\n"; // Option to change the binary input.
        cout << "0. Exit\n";           // Option to stop the program.
        cout << "Enter choice: ";     // Ask for menu selection.

        if (!(cin >> choice)) // Try reading an integer; check for failure.
            break;           // Exit menu loop on invalid numeric input/EOF.

        if (choice == 0) // Did the user select Exit?
            break;       // Exit the while loop.

        // && means logical AND: both comparisons must be true.
        else if (choice >= 1 && choice <= 6)
            show(choice); // Pass selected scheme to show().

        else if (choice == 7) { // User wants to change the binary data.

            if (!readData()) // Read and validate the replacement data.
                break;       // Exit if reading fails.
        }
        else {
            cout << "Invalid choice\n"; // Reject out-of-range menu numbers.
        }
    }

    return 0; // End program normally (successful exit status).
}

/*
================================================================
ALGORITHM (FOR PRACTICAL AND VIVA)
================================================================

1. Start.
2. Read the binary data as a string.
3. Validate that every character is either 0 or 1.
   If invalid, ask for input again. If reading fails, exit.
4. Display the menu of six line coding schemes, new data and exit.
5. Read the user's choice.
   a. If choice is 0, stop.
   b. If choice is 7, read new binary data and repeat the menu.
   c. If choice is outside 1-6 (and not 0 or 7), display an error.
   d. If input fails, stop.
6. For a valid encoding choice, create an empty signal vector.
7. Set level = -1, except Differential Manchester starts at +1.
8. For each bit, calculate first half (a) and second half (b):
   - Unipolar NRZ: 1 = ++, 0 = 00.
   - Polar NRZ: 1 = ++, 0 = --.
   - NRZ-I: flip level for 1, keep level for 0; a = b = level.
   - Bipolar AMI: alternate polarity for 1; use zero for 0.
   - Manchester: 0 = +-, 1 = -+.
   - Differential Manchester: flip at beginning for 0 only;
     always flip at middle; remember ending level.
9. Append a and b to the signal vector for each bit.
10. Return the encoded signal to show().
11. Print the original data and encoded voltage symbols.
12. Draw three waveform rows: +V, zero and -V.
    For each row, print ---- wherever a sample equals that row.
13. Return to the menu (step 4).
14. Stop.

================================================================
QUICK DRY RUN (INPUT: 1010)
================================================================
Scheme                    Bit 1   Bit 0   Bit 1   Bit 0
Unipolar NRZ                ++      00      ++      00
Polar NRZ                   ++      --      ++      --
NRZ Inverted                ++      ++      --      --
Bipolar AMI                 ++      00      --      00
Manchester                  -+      +-      -+      +-
Differential Manchester     +-      +-      -+      -+

The Manchester convention used here is 0 = high-to-low and
1 = low-to-high. Some textbooks use the opposite convention.

================================================================
VIVA QUICK REVISION
================================================================
Q: Why use a vector instead of an ordinary array?
A: Input length is not fixed; a vector grows dynamically.

Q: Why store two samples per bit?
A: To represent first and second halves, including mid-bit changes.

Q: Why use a string instead of an integer for binary data?
A: To process each bit separately and preserve leading zeros.

Q: Difference between NRZ-I and Bipolar AMI?
A: NRZ-I flips level for 1 and retains it for 0. AMI alternates
   polarity for successive 1s and represents 0 using zero voltage.

Q: Difference between Manchester and Differential Manchester?
A: Both always transition in the middle. Manchester uses the
   direction of that transition to represent the bit. Differential
   Manchester uses the presence or absence of a beginning transition.

Q: Why remember level = b in Differential Manchester?
A: The next bit's beginning is based on the previous ending level.

Q: Difference between break and return?
A: break exits the nearest loop or switch. return exits a function.

Q: What is the time and space complexity?
A: For N input bits, encoding and displaying take O(N) time.
   The signal vector stores 2*N integers, so it takes O(N) space.

Q: Does this program transmit data over a network?
A: No. It simulates digital signal encoding and prints a waveform.

================================================================
COMPILE AND RUN (WINDOWS POWERSHELL)
================================================================
g++ -std=c++14 1.cpp -o 1.exe
.\1.exe

Sample input: 1010
Choose any option from 1 to 6 to see its encoding.
*/
