// Affiche le carre des entiers pairs entre 0 et 3, et 0 pour les impairs.
int limite = 4;

bool estPair(int n) {
    return n % 2 == 0;
}

int main() {
    int i = 0;
    while (i < limite) {
        bool pair = estPair(i);
        if (pair) {
            print i * i;
        } else {
            print 0;
        }
        i = i + 1;
    }
    return 0;
}
