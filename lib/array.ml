// Bibliothèque Array - Opérations sur tableaux

func int sum_int(int tab[], int n) {
    int total = 0;
    for (int i = 0; i < n; i += 1) {
        total += tab[i];
    }
    return total;
}

func float sum_float(float tab[], int n) {
    float total = 0.0;
    for (int i = 0; i < n; i += 1) {
        total += tab[i];
    }
    return total;
}

func int find_max(int tab[], int n) {
    if (n <= 0) {
        return 0;
    }
    int max_val = tab[0];
    for (int i = 1; i < n; i += 1) {
        if (tab[i] > max_val) {
            max_val = tab[i];
        }
    }
    return max_val;
}

func int find_min(int tab[], int n) {
    if (n <= 0) {
        return 0;
    }
    int min_val = tab[0];
    for (int i = 1; i < n; i += 1) {
        if (tab[i] < min_val) {
            min_val = tab[i];
        }
    }
    return min_val;
}
