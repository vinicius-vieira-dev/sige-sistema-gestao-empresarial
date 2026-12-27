# SIGE — Sistema Integrado de Gestão Empresarial

Projeto acadêmico em grupo, desenvolvido em C e executado no terminal. O sistema simula o fluxo completo de um pedido em uma indústria de peças de aço:

**Pedido → Engenharia/Qualidade → Logística (frete) → RH → Financeiro**

Cada módulo recebe os resultados do anterior por meio de `structs`, sem variáveis globais de estado.

## Módulos e autores

| Módulo | Responsável |
|---|---|
| Engenharia de Produção e Controle de Qualidade | Felipe |
| Logística (cálculo do frete) | Larissa |
| RH (simulador de salário líquido) | Lucas e Carlos |
| **Financeiro (análise da empresa / DRE)** | **Vinicius Vieira Santos** |

## O que o sistema faz

- Dimensiona o pedido (área, perímetro, chapas com margem de material, peso do aço e tempo de produção)
- Faz controle de qualidade por amostragem, com faixa de tolerância de peso; lote reprovado bloqueia o pedido
- Escolhe o veículo pelo peso da carga (moto, Fiorino ou caminhão), calcula viagens, combustível, taxas e frete mínimo
- Simula salários brutos, descontos e líquidos da equipe fixa e do motorista
- **Módulo Financeiro:** monta a DRE do pedido — receita das peças e do frete, imposto, receita líquida, CMV, lucro bruto, despesas com salários fixos, lucro líquido e margem líquida — com diagnóstico automático (crítico, alerta, saudável ou excelente)
- Salva cada pedido aprovado em `historico_pedidos.txt` e permite consultar o histórico
- Valida todas as entradas do usuário antes de calcular

## Tecnologias

- Linguagem C
- `structs` para integração entre módulos
- Leitura e escrita em arquivo texto
- Execução em terminal

## Como compilar e executar

```bash
gcc sige.c -o sige
./sige
```
