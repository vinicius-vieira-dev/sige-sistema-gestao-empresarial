/* ======================================================================
   SIGE - SISTEMA INTEGRADO DE GESTAO EMPRESARIAL
   ----------------------------------------------------------------------
   Modulo 1 - Engenharia de Producao e Controle de Qualidade : Felipe
   Modulo 2 - Logistica (calculo do frete)                   : Larissa
   Modulo 3 - RH (simulador de salario liquido)              : Lucas e Carlos
   Modulo 4 - Financeiro (analise da empresa)                : Vinicius

   Fluxo: PEDIDO -> ENGENHARIA/QUALIDADE -> FRETE -> RH -> FINANCEIRO
   Cada modulo recebe os resultados do anterior por meio de structs.

   Compilar:  gcc sige.c -o sige
   ====================================================================== */

#include <stdio.h>
#include <stdlib.h>

#define PI 3.14159265

/* ---------------- PARAMETROS GERAIS (facil de ajustar) ---------------- */
#define MARGEM_MATERIAL   1.10   /* 10% de sobra de material            */
#define TAM_LOTE          5      /* pecas medidas no controle de qualidade */
#define HORAS_POR_DIA     8.0    /* jornada para estimar dias de producao */
#define MAX_PEDIDO        10000000

/* Logistica */
#define PRECO_COMBUSTIVEL 6.20   /* R$ por litro (fixo)                 */
#define FRETE_MINIMO      50.00  /* R$                                  */
#define PCT_MOTORISTA     0.70   /* motorista recebe 70% do frete       */
#define PCT_RECEITA_FRETE 0.30   /* 30% do frete e receita da empresa   */

/* RH */
#define SALARIO_BASE      1621.00 /* salario base dos funcionarios fixos */
#define DESC_FIXOS        0.06    /* desconto dos funcionarios fixos      */
#define DESC_MOTORISTA    0.04    /* desconto do motorista                */
#define QTD_FIXOS         4       /* 1 atendente + 3 auxiliares           */

/* Financeiro */
#define CMV_POR_KG        3.85    /* R$ por kg de aco (fixo)              */
#define IMPOSTO           0.15    /* 15% sobre a receita bruta            */

#define ARQ_HISTORICO "historico_pedidos.txt"

/* ======================= CATALOGO DE PECAS (Felipe) ======================= */
typedef struct
{
    const char *nome;
    double area;         /* m2 por peca                       */
    double perimetro;    /* m por peca                        */
    double pesoPadrao;   /* kg por peca (aco)                 */
    double tolerancia;   /* kg de tolerancia (+/-)            */
    double tempoMin;     /* minutos de producao por peca      */
    double cobertura;    /* m2 cobertos por 1 chapa           */
    double precoVenda;   /* R$ por peca vendida ao cliente    */
} Peca;

static const Peca catalogo[3] =
{
    /* 1 - Retangular: area = b*h ; perimetro = 2*(b+h)       (2.0 x 1.5) */
    { "Retangular (2.0m x 1.5m)",
      2.0 * 1.5, 2 * (2.0 + 1.5),
      12.0, 1.5, 15.0, 3.0, 95.00 },

    /* 2 - Circular: area = PI*r^2 ; perimetro = 2*PI*r       (raio 0.8) */
    { "Circular (raio 0.8m)",
      PI * 0.8 * 0.8, 2 * PI * 0.8,
      9.0, 1.2, 10.0, 2.0, 72.00 },

    /* 3 - Trapezoidal: area = ((B+b)*h)/2 ; perimetro = soma dos lados */
    { "Trapezoidal (bases 2.0m/1.0m, altura 1.2m)",
      ((2.0 + 1.0) * 1.2) / 2, 2.0 + 1.0 + 1.3 + 1.3,
      14.0, 1.8, 20.0, 3.5, 110.00 }
};

/* ======================= STRUCTS QUE LIGAM OS MODULOS ======================= */
typedef struct
{
    int    peca;          /* 1, 2 ou 3 */
    int    quantidade;
    double distanciaKm;
} Pedido;

typedef struct
{
    double areaTotal, perimetroTotal;
    double qtdBruta, qtdComMargem;
    int    qtdChapas;
    double pesoMateriaPrimaKg;   /* vai para Logistica e Financeiro */
    double tempoTotalMin, tempoTotalHoras, diasProducao;
} ResultadoEngenharia;

typedef struct
{
    double media, maior, menor, limInf, limSup;
    int    aprovado;
} ResultadoQualidade;

typedef struct
{
    const char *veiculo;
    double pesoCarga;
    int    viagens;
    double consumo, litros, custoCombustivel, taxa;
    double valorFrete;           /* cobrado do cliente               */
    double salarioMotorista;     /* 70% do frete                     */
    double receitaFrete;         /* 30% do frete                     */
} ResultadoFrete;

typedef struct
{
    const char *cargo;
    double bruto, desconto, liquido;
} Funcionario;

typedef struct
{
    Funcionario fixos[QTD_FIXOS];
    Funcionario motorista;
    double despesaFixaBruta;     /* soma dos salarios brutos fixos   */
} ResultadoRH;

typedef struct
{
    double receitaPecas, receitaFrete, receitaBruta;
    double imposto, receitaLiquida;
    double cmv, lucroBruto, despesas, lucroLiquido, margemLiquida;
} ResultadoFinanceiro;

/* ======================= FUNCOES DE ENTRADA SEGURA ======================= */
static void limparBuffer(void)
{
    int c;
    while ((c = getchar()) != '\n' && c != EOF) { }
}

static int lerInt(const char *msg, int min, int max)
{
    int v, r;
    for (;;)
    {
        printf("%s", msg);
        r = scanf("%d", &v);
        if (r == EOF) exit(1);
        limparBuffer();
        if (r == 1 && v >= min && v <= max) return v;
        printf("  Valor invalido! Digite um numero entre %d e %d.\n", min, max);
    }
}

static double lerDouble(const char *msg)
{
    double v;
    int r;
    for (;;)
    {
        printf("%s", msg);
        r = scanf("%lf", &v);
        if (r == EOF) exit(1);
        limparBuffer();
        if (r == 1 && v > 0) return v;
        printf("  Valor invalido! Digite um numero maior que zero.\n");
    }
}

/* arredonda para cima sem precisar de math.h (valores positivos) */
static int arredondarCima(double x)
{
    int n = (int) x;
    if (x > n) n++;
    return n;
}

/* ======================= PEDIDO ======================= */
static Pedido receberPedido(void)
{
    Pedido p;
    int i;

    printf("\n==================================================\n");
    printf("            RECEBIMENTO DO PEDIDO\n");
    printf("==================================================\n");
    printf("Pecas disponiveis no catalogo:\n");
    for (i = 0; i < 3; i++)
        printf("%d - %s\n", i + 1, catalogo[i].nome);

    p.peca        = lerInt("Escolha a peca do pedido: ", 1, 3);
    p.quantidade  = lerInt("Quantidade de pecas do pedido: ", 1, MAX_PEDIDO);
    p.distanciaKm = lerDouble("Distancia ate o cliente (km): ");
    return p;
}

/* ======================= MODULO 1 - ENGENHARIA (Felipe) ======================= */
static ResultadoEngenharia calcularEngenharia(Pedido p)
{
    const Peca *pc = &catalogo[p.peca - 1];
    ResultadoEngenharia e;

    e.areaTotal       = pc->area * p.quantidade;
    e.perimetroTotal  = pc->perimetro * p.quantidade;

    e.qtdBruta        = e.areaTotal / pc->cobertura;
    e.qtdComMargem    = e.qtdBruta * MARGEM_MATERIAL;
    e.qtdChapas       = arredondarCima(e.qtdComMargem);

    /* peso do aco = peso padrao da peca x quantidade */
    e.pesoMateriaPrimaKg = pc->pesoPadrao * p.quantidade;

    e.tempoTotalMin   = pc->tempoMin * p.quantidade;
    e.tempoTotalHoras = e.tempoTotalMin / 60.0;
    e.diasProducao    = e.tempoTotalHoras / HORAS_POR_DIA;
    return e;
}

static void exibirEngenharia(Pedido p, ResultadoEngenharia e)
{
    printf("\n----- ENGENHARIA: DIMENSIONAMENTO DO PEDIDO -----\n");
    printf("Peca: %s | Quantidade: %d\n", catalogo[p.peca - 1].nome, p.quantidade);
    printf("Area total: %.2f m2 | Perimetro total: %.2f m\n", e.areaTotal, e.perimetroTotal);
    printf("Chapas sem margem: %.2f | com margem de 10%%: %.2f\n", e.qtdBruta, e.qtdComMargem);
    printf("Chapas a comprar (arredondado): %d\n", e.qtdChapas);
    printf("Peso total de aco: %.2f kg\n", e.pesoMateriaPrimaKg);
    printf("Tempo total: %.1f min (%.2f horas, ~%.1f dias de %.0fh)\n",
           e.tempoTotalMin, e.tempoTotalHoras, e.diasProducao, HORAS_POR_DIA);
}

/* ======================= MODULO 1 - QUALIDADE (Felipe) ======================= */
static ResultadoQualidade controleQualidade(Pedido p)
{
    const Peca *pc = &catalogo[p.peca - 1];
    ResultadoQualidade q;
    double soma = 0, peso;
    int i;

    printf("\n----- CONTROLE DE QUALIDADE -----\n");
    printf("Peso padrao: %.2f kg (tolerancia +/- %.2f kg)\n", pc->pesoPadrao, pc->tolerancia);
    printf("Informe o peso (kg) de %d pecas amostradas do lote:\n", TAM_LOTE);

    q.maior = 0;
    q.menor = 0;
    for (i = 1; i <= TAM_LOTE; i++)
    {
        char msg[32];
        sprintf(msg, "Peca %d (kg): ", i);
        peso = lerDouble(msg);
        soma += peso;
        if (i == 1 || peso > q.maior) q.maior = peso;
        if (i == 1 || peso < q.menor) q.menor = peso;
    }

    q.media  = soma / TAM_LOTE;
    q.limSup = pc->pesoPadrao + pc->tolerancia;
    q.limInf = pc->pesoPadrao - pc->tolerancia;

    /* aprovado somente se media, maior e menor estiverem na faixa */
    q.aprovado = 1;
    if (q.media < q.limInf || q.media > q.limSup) q.aprovado = 0;
    if (q.menor < q.limInf || q.maior > q.limSup) q.aprovado = 0;

    printf("\nMedia: %.2f kg | Maior: %.2f kg | Menor: %.2f kg\n", q.media, q.maior, q.menor);
    printf("Faixa aceita: %.2f kg a %.2f kg\n", q.limInf, q.limSup);
    if (q.aprovado)
        printf(">> LOTE APROVADO: pode ser comercializado.\n");
    else
        printf(">> LOTE REPROVADO: fora do padrao, nao pode ser comercializado!\n");
    return q;
}

/* ======================= MODULO 2 - LOGISTICA (Larissa) ======================= */
static ResultadoFrete calcularFrete(Pedido p, ResultadoEngenharia e)
{
    ResultadoFrete f;
    double capacidade, taxaPorViagem;

    f.pesoCarga = e.pesoMateriaPrimaKg;   /* peso vem da engenharia */

    /* escolha do veiculo pelo peso */
    if (f.pesoCarga <= 30)
    {
        f.veiculo = "Moto";     capacidade = 30;    f.consumo = 35; taxaPorViagem = 20;
    }
    else if (f.pesoCarga <= 650)
    {
        f.veiculo = "Fiorino";  capacidade = 650;   f.consumo = 10; taxaPorViagem = 80;
    }
    else
    {
        f.veiculo = "Caminhao"; capacidade = 10000; f.consumo = 4;  taxaPorViagem = 250;
    }

    /* se a carga passa da capacidade do veiculo, sao varias viagens */
    f.viagens = arredondarCima(f.pesoCarga / capacidade);

    f.litros           = f.viagens * p.distanciaKm / f.consumo;
    f.custoCombustivel = f.litros * PRECO_COMBUSTIVEL;
    f.taxa             = f.viagens * taxaPorViagem;

    f.valorFrete = f.custoCombustivel + f.taxa;
    if (f.valorFrete < FRETE_MINIMO) f.valorFrete = FRETE_MINIMO;

    f.salarioMotorista = f.valorFrete * PCT_MOTORISTA;
    f.receitaFrete     = f.valorFrete * PCT_RECEITA_FRETE;
    return f;
}

static void exibirFrete(Pedido p, ResultadoFrete f)
{
    printf("\n----- LOGISTICA: FRETE -----\n");
    printf("Veiculo: %s | Viagens: %d\n", f.veiculo, f.viagens);
    printf("Peso da carga: %.2f kg | Distancia: %.2f km\n", f.pesoCarga, p.distanciaKm);
    printf("Consumo: %.1f km/l | Combustivel: %.2f L (R$ %.2f)\n",
           f.consumo, f.litros, f.custoCombustivel);
    printf("Taxas: R$ %.2f\n", f.taxa);
    printf("VALOR DO FRETE: R$ %.2f\n", f.valorFrete);
    printf("  -> Motorista (70%%): R$ %.2f | Receita da empresa (30%%): R$ %.2f\n",
           f.salarioMotorista, f.receitaFrete);
}

/* ======================= MODULO 3 - RH (Lucas e Carlos) ======================= */
static Funcionario montarSalario(const char *cargo, double bruto, double pctDesc)
{
    Funcionario f;
    f.cargo    = cargo;
    f.bruto    = bruto;
    f.desconto = bruto * pctDesc;
    f.liquido  = bruto - f.desconto;
    return f;
}

static ResultadoRH calcularRH(ResultadoFrete fr)
{
    ResultadoRH r;
    int i;

    r.fixos[0] = montarSalario("Atendente",           SALARIO_BASE, DESC_FIXOS);
    r.fixos[1] = montarSalario("Auxiliar de Producao 1", SALARIO_BASE, DESC_FIXOS);
    r.fixos[2] = montarSalario("Auxiliar de Producao 2", SALARIO_BASE, DESC_FIXOS);
    r.fixos[3] = montarSalario("Auxiliar de Producao 3", SALARIO_BASE, DESC_FIXOS);

    /* motorista variavel: 70% do frete */
    r.motorista = montarSalario("Motorista (variavel)", fr.salarioMotorista, DESC_MOTORISTA);

    r.despesaFixaBruta = 0;
    for (i = 0; i < QTD_FIXOS; i++) r.despesaFixaBruta += r.fixos[i].bruto;
    return r;
}

static void exibirRH(ResultadoRH r)
{
    int i;
    printf("\n----- RH: SALARIOS -----\n");
    for (i = 0; i < QTD_FIXOS; i++)
        printf("%-24s bruto R$ %9.2f | desc R$ %7.2f | liquido R$ %9.2f\n",
               r.fixos[i].cargo, r.fixos[i].bruto, r.fixos[i].desconto, r.fixos[i].liquido);
    printf("%-24s bruto R$ %9.2f | desc R$ %7.2f | liquido R$ %9.2f\n",
           r.motorista.cargo, r.motorista.bruto, r.motorista.desconto, r.motorista.liquido);
    printf("Despesa fixa mensal (brutos): R$ %.2f\n", r.despesaFixaBruta);
}

/* ======================= MODULO 4 - FINANCEIRO (Vinicius) ======================= */
static ResultadoFinanceiro analiseFinanceira(Pedido p, ResultadoEngenharia e,
                                             ResultadoFrete f, ResultadoRH rh)
{
    ResultadoFinanceiro a;

    a.receitaPecas   = catalogo[p.peca - 1].precoVenda * p.quantidade;
    a.receitaFrete   = f.receitaFrete;                 /* so 30% do frete */
    a.receitaBruta   = a.receitaPecas + a.receitaFrete;

    a.imposto        = a.receitaBruta * IMPOSTO;
    a.receitaLiquida = a.receitaBruta - a.imposto;

    a.cmv            = e.pesoMateriaPrimaKg * CMV_POR_KG;
    a.lucroBruto     = a.receitaLiquida - a.cmv;

    /* os 70% do frete ja nao entram na receita, entao o motorista
       nao e descontado de novo aqui (evita contar duas vezes) */
    a.despesas       = rh.despesaFixaBruta;
    a.lucroLiquido   = a.lucroBruto - a.despesas;

    a.margemLiquida  = (a.receitaBruta > 0) ? (a.lucroLiquido / a.receitaBruta) * 100.0 : 0.0;
    return a;
}

static void exibirFinanceiro(Pedido p, ResultadoFinanceiro a)
{
    printf("\n================ ANALISE FINANCEIRA (DRE) ================\n");
    printf("Pecas vendidas:               %d\n", p.quantidade);
    printf("Receita das pecas:            R$ %14.2f\n", a.receitaPecas);
    printf("Receita do frete (30%%):       R$ %14.2f\n", a.receitaFrete);
    printf("RECEITA BRUTA:                R$ %14.2f\n", a.receitaBruta);
    printf("(-) Imposto (15%%):            R$ %14.2f\n", a.imposto);
    printf("RECEITA LIQUIDA:              R$ %14.2f\n", a.receitaLiquida);
    printf("(-) CMV (aco a R$ %.2f/kg):   R$ %14.2f\n", CMV_POR_KG, a.cmv);
    printf("LUCRO BRUTO:                  R$ %14.2f\n", a.lucroBruto);
    printf("(-) Despesas (salarios fixos):R$ %14.2f\n", a.despesas);
    printf("LUCRO LIQUIDO:                R$ %14.2f\n", a.lucroLiquido);
    printf("Margem liquida:               %14.2f %%\n", a.margemLiquida);
    printf("==========================================================\n");

    if (a.lucroLiquido <= 0)
        printf("DIAGNOSTICO: CRITICO! A empresa operou no PREJUIZO.\n");
    else if (a.margemLiquida < 8.0)
        printf("DIAGNOSTICO: ALERTA! Lucrativa, mas com margem BAIXA.\n");
    else if (a.margemLiquida <= 18.0)
        printf("DIAGNOSTICO: SAUDAVEL! Margem dentro da media do setor industrial.\n");
    else
        printf("DIAGNOSTICO: EXCELENTE! Alta rentabilidade e eficiencia de custos.\n");
}

/* ======================= HISTORICO EM ARQUIVO ======================= */
static void salvarHistorico(Pedido p, ResultadoEngenharia e, ResultadoFrete f,
                            ResultadoFinanceiro a)
{
    FILE *arq = fopen(ARQ_HISTORICO, "a");
    if (arq == NULL)
    {
        printf("Aviso: nao foi possivel salvar o historico.\n");
        return;
    }
    fprintf(arq, "Peca %d | Qtd %d | Dist %.1f km | Aco %.2f kg | Chapas %d | "
                 "Tempo %.2f h | Veiculo %s (%d viagens) | Frete R$ %.2f | "
                 "Receita R$ %.2f | Lucro liq. R$ %.2f | Margem %.2f%%\n",
            p.peca, p.quantidade, p.distanciaKm, e.pesoMateriaPrimaKg, e.qtdChapas,
            e.tempoTotalHoras, f.veiculo, f.viagens, f.valorFrete,
            a.receitaBruta, a.lucroLiquido, a.margemLiquida);
    fclose(arq);
    printf("(Pedido salvo em %s)\n", ARQ_HISTORICO);
}

static void verHistorico(void)
{
    char linha[512];
    FILE *arq = fopen(ARQ_HISTORICO, "r");
    printf("\n----- HISTORICO DE PEDIDOS -----\n");
    if (arq == NULL)
    {
        printf("Nenhum pedido registrado ainda.\n");
        return;
    }
    while (fgets(linha, sizeof(linha), arq) != NULL) printf("%s", linha);
    fclose(arq);
}

/* ======================= FLUXO COMPLETO DE UM PEDIDO ======================= */
static void processarPedido(void)
{
    Pedido p = receberPedido();

    /* 1) Engenharia e Qualidade */
    ResultadoEngenharia e = calcularEngenharia(p);
    exibirEngenharia(p, e);
    ResultadoQualidade q = controleQualidade(p);

    if (!q.aprovado)
    {
        printf("\nPedido BLOQUEADO: lote reprovado, frete e financeiro nao foram gerados.\n");
        return;
    }

    /* 2) Logistica */
    ResultadoFrete f = calcularFrete(p, e);
    exibirFrete(p, f);

    /* 3) RH */
    ResultadoRH rh = calcularRH(f);
    exibirRH(rh);

    /* 4) Financeiro */
    ResultadoFinanceiro a = analiseFinanceira(p, e, f, rh);
    exibirFinanceiro(p, a);

    salvarHistorico(p, e, f, a);
}

/* ======================= MENU PRINCIPAL ======================= */
int main(void)
{
    int opcao;

    do
    {
        printf("\n====================================================\n");
        printf("     SISTEMA INTEGRADO DE GESTAO EMPRESARIAL (SIGE)\n");
        printf("====================================================\n");
        printf("1 - Novo pedido (Engenharia > Frete > RH > Financeiro)\n");
        printf("2 - Ver historico de pedidos\n");
        printf("0 - Sair\n");
        printf("----------------------------------------------------\n");
        opcao = lerInt("Escolha uma opcao: ", 0, 2);

        switch (opcao)
        {
            case 1: processarPedido(); break;
            case 2: verHistorico();    break;
            case 0: printf("\nSaindo do sistema, ate logo!\n"); break;
        }
    } while (opcao != 0);

    return 0;
}
