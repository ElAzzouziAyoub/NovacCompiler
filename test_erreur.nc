int x;
int x;                      // semantique : deja declare
bool b = 5;                 // semantique : int au lieu de bool
int f(int a) { return a; }
void g() { return 1; }      // semantique : return d'une valeur dans une fonction void

int main() {
    int t[3];
    y = 1;                  // semantique : y non declare
    x = true;               // semantique : bool au lieu de int
    if (x) { }              // semantique : la condition doit etre bool
    t[5] = 1;               // semantique : indice hors limites
    x = f(1, 2);            // semantique : mauvais nombre d'arguments
    x = g();                // semantique : fonction void utilisee comme valeur
    x = t;                  // semantique : t n'est pas une variable
    break;                  // semantique : break hors boucle
    x = 3 $ 2;              // lexicale : caractere inconnu
    x = 12abc;              // lexicale : identificateur invalide
    while (x > ) { }        // syntaxique
    return 0;
}
