int f(int a) {
    return a;
}

int main() {
    int x = true;      // erreur de type
    y = 1;             // variable non declaree
    if (x) { }         // condition non booleenne
    x = f(1, 2);       // mauvais nombre d'arguments
    x = 3 $ 2;         // caractere inconnu
    while (x > ) { }   // expression incomplete
    return 0;
}
