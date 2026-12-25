// Test 4 : Imports multiples
import "lib/math.ml";
import "lib/array.ml";

print("Test imports multiples:");

// Utiliser math
int a = add(5, 3);
int b = mul(a, 2);
print("(5+3)*2 =");
print(b);

// Utiliser array
int nums[3];
nums[0] = 10;
nums[1] = 20;
nums[2] = 30;

int sum = sum_int(nums, 3);
print("Somme tableau:");
print(sum);
