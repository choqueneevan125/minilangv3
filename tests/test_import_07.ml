// Test 7 : Double import (doit être ignoré)
import "lib/math.ml";
import "lib/math.ml";

print("Test double import:");
int result = add(10, 20);
print(result);
