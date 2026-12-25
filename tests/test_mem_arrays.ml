func str[] mk() { str t[2]; t[0] = "a"; t[1] = "b"; return t; }
func int[] same(int t[]) { return t; }
int x[3];
int[] y = same(x);
for (int i = 0; i < 1000; i += 1) { str[] z = mk(); int[] w = same(y); }
str[] k = mk();
print(k[1]);
