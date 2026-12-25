// Test 3 : Import array
import "lib/array.ml";

print("Test array:");

int tab[5];
tab[0] = 10;
tab[1] = 20;
tab[2] = 30;
tab[3] = 40;
tab[4] = 50;

int total = sum_int(tab, 5);
print("Somme:");
print(total);

int maximum = find_max(tab, 5);
print("Maximum:");
print(maximum);

int minimum = find_min(tab, 5);
print("Minimum:");
print(minimum);
