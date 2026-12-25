// Test 1 : Import simple
import "lib/math.ml";

print("Test import math:");
int a = 10;
int b = 5;

print("10 + 5 =");
print(add(a, b));

print("10 - 5 =");
print(sub(a, b));

print("10 * 5 =");
print(mul(a, b));

print("max(10, 5) =");
print(max(a, b));

print("pow(2, 3) =");
print(pow(2, 3));
