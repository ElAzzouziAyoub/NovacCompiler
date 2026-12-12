/* ===== Programme de test NovaC ===== */

int  tab[10];          // tableau global
int  compteur = 0;     // variable globale initialisee
bool debug = false;

// fonction recursive
int fact(int n) {
    if (n <= 1) {
        return 1;
    }
    return n * fact(n - 1);
}

int fib(int n) {
    if (n < 2) { return n; }
    return fib(n - 1) + fib(n - 2);
}

bool estPair(int x) {
    return x % 2 == 0;
}

int max(int a, int b) {
    if (a > b) { return a; } else { return b; }
}

void remplir(int n) {
    int i;
    for (i = 0; i < n; i = i + 1) {
        tab[i] = i * i;
        compteur = compteur + 1;
    }
}

void jour(int j) {
    switch (j) {
        case 1: print "lundi"; break;
        case 2: print "mardi"; break;
        case 6:
        case 7: print "week-end"; break;
        default: print "autre jour";
    }
}

int main() {
    print "fact(5) =";
    print fact(5);              // 120
    print "fib(10) =";
    print fib(10);              // 55
    print max(3, 8);            // 8

    remplir(10);
    print tab[9];               // 81
    print compteur;             // 10

    // while avec break et continue : somme des pairs de 1 a 10
    int somme = 0;
    int i = 0;
    while (true) {
        i = i + 1;
        if (i > 10) { break; }
        if (!estPair(i)) { continue; }
        somme = somme + i;
    }
    print somme;                // 30

    // tableau local + do-while
    int t[5];
    int k = 0;
    do {
        t[k] = k * 10;
        k = k + 1;
    } while (k < 5);
    print t[4];                 // 40

    // switch
    jour(2);                    // mardi
    jour(6);                    // week-end
    jour(9);                    // autre jour

    // booleens
    bool ok = estPair(4) && !debug;
    print ok;                   // 1
    print -max(-3, -7) * 2;     // 6
    return 0;
}
