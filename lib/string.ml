// Bibliothèque String - Manipulation de chaînes

func str repeat(str s, int n) {
    str result = "";
    for (int i = 0; i < n; i += 1) {
        result += s;
    }
    return result;
}

func bool starts_with(str s, str prefix) {
    int prefix_len = prefix.length;
    if (s.length < prefix_len) {
        return false;
    }
    str start = s.substring(0, prefix_len);
    if (start == prefix) {
        return true;
    }
    return false;
}

func bool ends_with(str s, str suffix) {
    int s_len = s.length;
    int suffix_len = suffix.length;
    if (s_len < suffix_len) {
        return false;
    }
    str end = s.substring(s_len - suffix_len, s_len);
    if (end == suffix) {
        return true;
    }
    return false;
}
