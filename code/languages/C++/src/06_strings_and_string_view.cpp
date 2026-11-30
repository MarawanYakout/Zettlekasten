// -----------------------------------------------------------------------------
// 06_strings_and_string_view.cpp - Working with Text
//
// Concept: C strings (null-terminated char arrays), std::string (an owning,
//          growable string), the Small String Optimization, common string
//          operations, number <-> text conversion, std::string_view (a cheap
//          non-owning view), raw string literals, and UTF-8 basics.
// Use Case: Parsing config files, building log messages, handling user names,
//          HTTP headers, JSON... Text processing is everywhere, and string
//          copies are one of the most common hidden costs in C++ programs.
//
// Build:   g++ -std=c++20 -Wall -Wextra -Wpedantic -O2 -g src/06_strings_and_string_view.cpp -o 06_strings
// Run:     ./06_strings
// -----------------------------------------------------------------------------

#include <cctype>       // std::toupper.
#include <charconv>     // std::from_chars: fastest, exception-free text -> number.
#include <cstring>      // std::strlen: the C way to measure a string.
#include <iostream>     // std::cout.
#include <stdexcept>    // std::out_of_range, std::invalid_argument.
#include <string>       // std::string, std::to_string, std::stoi.
#include <string_view>  // std::string_view.
#include <vector>       // std::vector (results of split).

// Bring the "s" and "sv" literal suffixes into scope. This narrow
// using-directive is the accepted idiom (it only imports operator""s etc.).
using namespace std::string_literals;       // "text"s  -> std::string
using namespace std::string_view_literals;  // "text"sv -> std::string_view

// -----------------------------------------------------------------------------
// A tokenizer built on string_view: splits `text` on `delimiter` WITHOUT
// copying any characters. Each piece is just (pointer, length) into `text`.
// The caller must keep the original text alive while using the pieces.
// -----------------------------------------------------------------------------
std::vector<std::string_view> split(std::string_view text, char delimiter)
{
    std::vector<std::string_view> parts;
    std::size_t start = 0;
    while (true) {
        const std::size_t end = text.find(delimiter, start); // npos if not found.
        if (end == std::string_view::npos) {
            parts.push_back(text.substr(start));             // The last piece. O(1), no copy.
            return parts;
        }
        parts.push_back(text.substr(start, end - start));
        start = end + 1;                                     // Skip the delimiter.
    }
}

// Taking std::string_view BY VALUE is the modern way to accept "any read-only
// text": it binds to std::string, string literals and other views, with no
// allocation. (A `const std::string&` parameter would force a literal to be
// converted into a temporary std::string, which may allocate.)
std::size_t count_vowels(std::string_view text)
{
    std::size_t vowels = 0;
    for (char c : text) {
        switch (c) {
            case 'a': case 'e': case 'i': case 'o': case 'u':
            case 'A': case 'E': case 'I': case 'O': case 'U':
                ++vowels;
                break;
            default:
                break;
        }
    }
    return vowels;
}

int main()
{
    // -------------------------------------------------------------------------
    // STEP 1: C strings - the inheritance from C
    // A C string is an array of char ending with a '\0' (zero byte) marker.
    // A literal like "hello" has type const char[6]: 5 letters + the '\0'.
    // Every C function (strlen, strcpy, printf) walks memory until it finds
    // that zero, so a missing terminator means reading past the end (UB), and
    // strlen is O(n) because the length is not stored anywhere.
    // -------------------------------------------------------------------------
    std::cout << "--- STEP 1: C strings ---\n";
    const char* c_string = "hello";
    std::cout << "sizeof(\"hello\") = " << sizeof("hello") << " (includes the '\\0')\n";
    std::cout << "strlen(c_string) = " << std::strlen(c_string) << " (counted at runtime)\n";

    // -------------------------------------------------------------------------
    // STEP 2: std::string - an owning, growable string
    // std::string manages its own buffer: it allocates, grows and frees memory
    // automatically (RAII, lesson 09). It stores its size, so size() is O(1),
    // and it can contain '\0' bytes in the middle.
    // Small String Optimization (SSO): short strings (up to 15 chars in
    // libstdc++) are stored INSIDE the 32-byte string object itself, so they
    // never touch the heap. Longer strings allocate.
    // -------------------------------------------------------------------------
    std::cout << "\n--- STEP 2: std::string basics ---\n";
    std::string name = "Grace";                  // Copy from a literal.
    std::string surname{"Hopper"};
    std::string full = name + " " + surname;     // Concatenation creates a new string.
    full += ", rear admiral";                    // Append in place.
    std::cout << full << '\n';
    std::cout << "size = " << full.size() << ", empty = " << std::boolalpha << full.empty() << '\n';
    std::cout << "sizeof(std::string) = " << sizeof(std::string)
              << " bytes (pointer + size + 16-byte inline buffer)\n";

    std::string repeated(5, '*');                // Constructor: 5 copies of '*'.
    std::cout << "repeated = " << repeated << '\n';

    // -------------------------------------------------------------------------
    // STEP 3: Element access
    // s[i]     no bounds check: an out-of-range index is undefined behaviour.
    // s.at(i)  checks the index and throws std::out_of_range if it is invalid.
    // Industrial Note: [] in hot loops where the index is provably valid; at()
    // (or explicit checks) wherever the index comes from outside input.
    // -------------------------------------------------------------------------
    std::cout << "\n--- STEP 3: element access ---\n";
    std::cout << "name[0] = " << name[0] << ", front = " << name.front()
              << ", back = " << name.back() << '\n';
    try {
        std::cout << name.at(100);               // Index 100 does not exist.
    } catch (const std::out_of_range&) {         // Exceptions are covered in lesson 16.
        std::cout << "name.at(100) threw std::out_of_range\n";
    }

    // -------------------------------------------------------------------------
    // STEP 4: Searching, slicing and editing
    // find() returns the index of the first match, or std::string::npos (the
    // largest size_t value) when nothing is found. ALWAYS compare with npos.
    // -------------------------------------------------------------------------
    std::cout << "\n--- STEP 4: search and edit ---\n";
    std::string sentence = "the quick brown fox jumps over the lazy dog";
    std::cout << "find(\"fox\")   = " << sentence.find("fox") << '\n';
    std::cout << "rfind(\"the\")  = " << sentence.rfind("the") << " (search from the end)\n";
    std::cout << "find(\"cat\") == npos ? " << (sentence.find("cat") == std::string::npos) << '\n';
    std::cout << "substr(4, 5)  = \"" << sentence.substr(4, 5) << "\" (returns a NEW std::string copy)\n";
    std::cout << "starts_with(\"the\") = " << sentence.starts_with("the")   // C++20.
              << ", ends_with(\"dog\") = " << sentence.ends_with("dog") << '\n';

    sentence.replace(sentence.find("lazy"), 4, "sleepy"); // Replace 4 chars at position.
    sentence.insert(0, ">> ");                            // Insert at the front.
    sentence.erase(sentence.size() - 4);                  // Erase from index to end: drops " dog".
    std::cout << "edited: " << sentence << '\n';

    // Comparison is lexicographic (dictionary order, by character code).
    std::cout << "\"apple\" < \"banana\" : " << ("apple"s < "banana"s) << '\n';
    std::cout << "\"Zebra\" < \"apple\"  : " << ("Zebra"s < "apple"s)
              << " (uppercase letters have smaller ASCII codes)\n";

    // Converting case: std::toupper expects an unsigned char value. Passing a
    // plain char that holds a negative value (non-ASCII byte) is UB, hence the cast.
    std::string shout = "quiet please";
    for (char& c : shout) {                               // char& so we modify in place.
        c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    }
    std::cout << "toupper: " << shout << '\n';

    // -------------------------------------------------------------------------
    // STEP 5: Capacity, reserve, and the cost of growing
    // size() is how many chars are used; capacity() is how many fit before a
    // reallocation. Growing past capacity allocates a bigger block (usually
    // double), copies everything, and frees the old block.
    // Industrial Note: If you know the final size, call reserve() first to do
    // a single allocation. Exact capacities are implementation details.
    // -------------------------------------------------------------------------
    std::cout << "\n--- STEP 5: capacity ---\n";
    std::string growing;
    std::cout << "empty string capacity (SSO buffer) = " << growing.capacity() << '\n';
    growing.reserve(100);
    std::cout << "after reserve(100), capacity >= 100: " << (growing.capacity() >= 100) << '\n';
    for (int i = 0; i < 10; ++i) {
        growing += std::to_string(i);                     // No reallocation: room was reserved.
    }
    std::cout << "built: " << growing << '\n';

    // -------------------------------------------------------------------------
    // STEP 6: Numbers <-> text
    //   std::to_string(n)   number -> string.
    //   std::stoi / stod    string -> number; THROWS on bad input.
    //   std::from_chars     string -> number; no exceptions, no allocation,
    //                       no locale: the fastest option (C++17).
    // -------------------------------------------------------------------------
    std::cout << "\n--- STEP 6: conversions ---\n";
    std::cout << "to_string(3.5) = " << std::to_string(3.5) << '\n';
    std::cout << "stoi(\"1234\") + 1 = " << std::stoi("1234") + 1 << '\n';
    try {
        [[maybe_unused]] const int bad = std::stoi("abc");
    } catch (const std::invalid_argument&) {
        std::cout << "stoi(\"abc\") threw std::invalid_argument\n";
    }
    const std::string_view input = "8080 rest";
    int port = 0;
    const auto [rest, error] = std::from_chars(input.data(), input.data() + input.size(), port);
    if (error == std::errc{}) {                           // errc{} means success.
        std::cout << "from_chars parsed port " << port << ", stopped at \""
                  << std::string_view(rest, input.data() + input.size() - rest) << "\"\n";
    }

    // -------------------------------------------------------------------------
    // STEP 7: std::string_view - a window onto someone else's characters
    // A string_view is just {const char* data; size_t size;}: 16 bytes. It does
    // NOT own memory, never allocates, and its substr() is O(1). Ideal for
    // read-only function parameters and for parsing.
    // -------------------------------------------------------------------------
    std::cout << "\n--- STEP 7: string_view ---\n";
    std::cout << "sizeof(std::string_view) = " << sizeof(std::string_view) << '\n';
    const std::string csv = "id,name,email,role";
    const std::vector<std::string_view> fields = split(csv, ',');
    std::cout << "split into " << fields.size() << " fields:";
    for (std::string_view field : fields) {               // Views are cheap: copy them freely.
        std::cout << " [" << field << ']';
    }
    std::cout << '\n';
    std::cout << "vowels in a literal : " << count_vowels("Programming in C++") << '\n';
    std::cout << "vowels in a string  : " << count_vowels(full) << '\n';

    std::string_view trimmed = "   padded   "sv;
    trimmed.remove_prefix(trimmed.find_first_not_of(' '));        // O(1): just moves the pointer.
    trimmed.remove_suffix(trimmed.size() - trimmed.find_last_not_of(' ') - 1);
    std::cout << "trimmed view = [" << trimmed << "]\n";

    // DANGER ZONE: a view must never outlive the characters it looks at.
#if 0
    std::string_view dangling = "temp"s + "orary";  // The std::string temporary dies at the ';'.
    std::cout << dangling;                          // Reads freed memory: UB.

    std::string_view get_name() { std::string local = "x"; return local; } // Dangles on return.

    // A view is not guaranteed to be null-terminated, so never pass
    // view.data() to a C function that expects a '\0'-terminated string.
    std::printf("%s", trimmed.data());              // Would print "padded   " and beyond.
#endif

    // -------------------------------------------------------------------------
    // STEP 8: Literals: raw strings and suffixes
    // A raw string R"(...)" ignores escape sequences: ideal for regexes,
    // Windows paths, JSON snippets. The "s" suffix makes a std::string, so
    // "a"s + "b"s works (two plain literals cannot be added with +).
    // -------------------------------------------------------------------------
    std::cout << "\n--- STEP 8: literals ---\n";
    const std::string path = R"(C:\Users\ada\notes.txt)";  // No need to write \\ .
    const std::string json = R"({"lang": "C++", "year": 1985})";
    std::cout << path << '\n' << json << '\n';
    auto made_with_suffix = "con"s + "cat"s;                // std::string + std::string.
    std::cout << made_with_suffix << '\n';

    // -------------------------------------------------------------------------
    // STEP 9: Bytes are not characters (UTF-8)
    // std::string stores BYTES. In UTF-8 (the de-facto standard encoding) one
    // visible character can take 1 to 4 bytes, so size() counts bytes.
    // Industrial Note: For real text processing (case-folding, counting
    // user-visible characters, sorting names) use a Unicode library like ICU.
    // -------------------------------------------------------------------------
    std::cout << "\n--- STEP 9: UTF-8 ---\n";
    const std::string cafe = "caf\u00e9";                   // e-acute is 2 bytes in UTF-8.
    std::cout << cafe << " has 4 visible characters but size() = " << cafe.size() << '\n';

    return 0;
}
