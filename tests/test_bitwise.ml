int a = 12;
int b = 10;
print(a & b); print(a | b); print(a ^ b); print(~a); print(a << 2); print(a >> 2); print(-8 >> 1);
print(0xFF); print(0b1010); print(0xFFFFFFFF); print(1 << 31);
int x = 6;
if ((x & 1) == 0) { print("pair"); }
print(1 | 2 ^ 3 & 4 << 1);
x &= 5; print(x); x |= 8; print(x); x ^= 3; print(x); x <<= 4; print(x); x >>= 2; print(x);
int t[3];
t[1] = 7; t[1] <<= 3; t[1] ^= 1; print(t[1]);
bool f = true;
print(f & 1);
print(12 & 10 | 1);
func int popcount(int n) { int c = 0; while (n != 0) { n &= n - 1; c += 1; } return c; }
print(popcount(0xF0F)); print(popcount(~0));
print(a < b && a & b || false);
print(x & 1 == 0);
print((x & 1) == 0);
print(1 || 0 && 0);
print(2 == 1 < 3);
print(1 < 2 < 3);
