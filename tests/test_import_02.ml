// Test 2 : Import string
import "lib/string.ml";

print("Test string:");

str msg = "Hello";
str repeated = repeat(msg, 3);
print(repeated);

bool starts = starts_with("Hello World", "Hello");
print("Starts with Hello:");
print(starts);

bool ends = ends_with("test.ml", ".ml");
print("Ends with .ml:");
print(ends);
