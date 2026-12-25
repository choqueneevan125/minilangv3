// Bibliothèque Math - Fonctions mathématiques

func int add(int a, int b) {
    return a + b;
}

func int sub(int a, int b) {
    return a - b;
}

func int mul(int a, int b) {
    return a * b;
}

func int div(int a, int b) {
    if (b != 0) {
        return a / b;
    }
    return 0;
}

func int abs(int x) {
    if (x < 0) {
        return -x;
    }
    return x;
}

func int max(int a, int b) {
    if (a > b) {
        return a;
    }
    return b;
}

func int min(int a, int b) {
    if (a < b) {
        return a;
    }
    return b;
}

func int pow(int base, int exp) {
    int result = 1;
    for (int i = 0; i < exp; i += 1) {
        result = result * base;
    }
    return result;
}
