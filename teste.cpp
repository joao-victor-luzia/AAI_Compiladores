// Exemplo simples de codigo C++ para testar o semi-compilador

class Main {
private:
    int contador;
    float taxa;
    bool ativo;

public:
    void iniciar() {
        contador = 0;
        taxa = 1.5;
        ativo = true;
    }

    int somar(int a, int b) {
        int resultado = a + b;
        if (resultado > 10) {
            contador++;
        } else {
            contador = contador + 1;
        }
        return resultado;
    }

    void contarAte(int limite) {
        int i = 0;
        while (i < limite) {
            i = i + 1;
        }
    }
};

/* Funcao principal de entrada */
int main() {
    int x = 5;
    int y = 7;
    int total = somar(x, y);
    return 0;
}
