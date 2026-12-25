int t[2];
str u[2];
print(t);
print(u);
str s = u;
if (s == u) { print("eq"); }
s = "a" ;
if (u == "a") { print("x"); }
func void f(str a) { print(a); }
f(u);
func int[] g() { }
int[] z = g();
print("fin");
