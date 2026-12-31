# PortWatch

[English](README.md) | Português (Brasil)

Um servidor TCP simples em C (sockets POSIX) que escuta em uma ou mais portas, aceita conexões e responde com o endereço IP do cliente.

Esta versão usa `poll()` para monitorar múltiplos sockets de escuta em um único processo.

## Casos de uso

O PortWatch é útil quando você precisa confirmar como um serviço remoto enxerga a sua conexão:

- **Descobrir seu IP de saída**: identificar o IP público/de saída usado por um cliente atrás de NAT ou firewall.
- **Verificar roteamento por porta ou por serviço**: quando portas ou destinos diferentes podem sair por links diferentes (por exemplo, multi-WAN ou policy routing), conecte-se em cada porta escutada para ver qual IP de origem é usado.
- **Validar comportamento de firewall/NAT**: confirmar se uma porta TCP específica é acessível a partir da rede do cliente e qual IP de origem chega ao servidor.
- **Coletar o IP de origem para allowlist**: descobrir rapidamente qual endereço IP precisa ser liberado em um serviço remoto ou regra de firewall.

## Estrutura do projeto

```text
PortWatch/
├── src/
│   ├── main.c      # parsing de argumentos e ponto de entrada do programa
│   ├── server.c    # cria sockets, loop com poll() e tratamento de clientes
│   ├── logger.c    # logs com timestamp
│   ├── utils.c     # validação/conversão de portas
│   └── config.c    # carrega portas a partir de um arquivo de configuração
├── include/
│   ├── server.h
│   ├── logger.h
│   ├── utils.h
│   └── config.h
├── Makefile
├── LICENSE
├── README.md
├── README.pt-BR.md
└── portwatch.conf.example
```

## Build

```bash
make
```

Isso gera o binário `./pw`.

## Uso

```bash
./pw [options] <port1> [port2] [port3]...
```

Opções:

- `-c, --config <file>`: carrega portas a partir de um arquivo de configuração
- `-h, --help`: exibe a ajuda

Exemplos:

```bash
./pw 8080 8081 9000
./pw -c /etc/portwatch/portwatch.conf
./pw --config /etc/portwatch/portwatch.conf
./pw -c ports.conf 9000            # combina config e porta(s) extra(s)
```

Exemplo de `portwatch.conf` (uma porta por linha):

```ini
8080
8081
9000
```

Exemplo de saída:

```text
[2026-12-30 22:10:00] server listening ports=8080,8081
[2026-12-30 22:10:05] tcp src=127.0.0.1 sport=54321 dport=8080
```

## Teste rápido

Em outro terminal, execute:

```bash
nc 127.0.0.1 8080
```

O servidor registra a conexão e envia de volta o endereço IP do cliente.

## Limpeza

```bash
make clean
```

## TODO

- [ ] Adicionar suporte a IPv6 (escuta dual-stack e reporte do endereço do cliente)
- [ ] Adicionar suporte a UDP (reportar IP/porta de origem via UDP)

## Licença

Este projeto está licenciado sob a licença MIT — consulte o arquivo [LICENSE](LICENSE).
