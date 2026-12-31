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
├── portwatch.conf.example
└── portwatch.service.example
```

## Build

```bash
make
```

Isso gera o binário `pw`.

## Uso

Inicie o servidor informando uma ou mais portas de teste:

```bash
pw [options] <port1> [port2] [port3]...
```

Além das portas de teste, o servidor também escuta em uma porta para listar as portas configuradas: **65535** por padrão, ou outra porta informada com `--list-port`.

Opções:

- `-c, --config <file>`: carrega portas a partir de um arquivo de configuração
- `-l, --list-port <port>`: porta para listar as portas configuradas (padrão: 65535)
- `-h, --help`: exibe a ajuda

Exemplos:

```bash
# Escuta nas portas de teste 8080/8081/9000 (lista de portas na 65535)
pw 8080 8081 9000

# Carrega as portas de teste do arquivo de configuração (lista na 65535 ou list-port do config)
pw -c /etc/portwatch/portwatch.conf

# Usa uma porta customizada (9999) para listar as portas (tem prioridade sobre o config)
pw -l 9999 8080 8081
pw --list-port 9999 8080 8081
```

### Listar as portas disponíveis pelo cliente

Para saber quais portas o servidor oferece, conecte-se na porta de listagem usando `nc` (ou `telnet`):

```bash
nc 192.168.1.10 65535        # porta de listagem padrão
# saída: 8080,8081,9000

# Se iniciado com --list-port 9999:
nc 192.168.1.10 9999
# saída: 8080,8081
```

Para saber seu IP de saída em um serviço, conecte-se em uma dessas portas de teste:

```bash
nc 192.168.1.10 8080
```

> Observação: a porta de listagem (padrão **65535**) devolve a lista de portas de teste em vez do IP do cliente.

Exemplo de `portwatch.conf` (uma porta de teste por linha, mais `list-port` opcional):

```ini
# Portas de teste (uma por linha)
8080
8081
9000

# Porta opcional para listar as portas de teste (padrão: 65535)
list-port 9999
```

- `list-port` também pode ser escrito como `list-port=9999` ou `--list-port 9999`.
- Se informado também na linha de comando, `--list-port` tem prioridade sobre o arquivo.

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

## Executar como serviço (systemd)

Um arquivo de exemplo está disponível em `portwatch.service.example`. Siga estes passos para instalar e executar como serviço:

**1. Compile e instale o binário em `/usr/local/bin/pw`:**

```bash
make
sudo make install
```

**2. Copie o arquivo de exemplo da unit para `/etc/systemd/system/portwatch.service`:**

```bash
sudo cp portwatch.service.example /etc/systemd/system/portwatch.service
```

**3. (Opcional) Se usar o arquivo de configuração no `ExecStart`, crie `/etc/portwatch/portwatch.conf`:**

```bash
sudo mkdir -p /etc/portwatch
sudo cp portwatch.conf.example /etc/portwatch/portwatch.conf
```

**4. Edite `/etc/systemd/system/portwatch.service` para ajustar as portas e o `ExecStart` se necessário:**

```bash
sudoedit /etc/systemd/system/portwatch.service
```

**5. Recarregue o systemd, habilite o serviço no boot e inicie-o agora:**

```bash
sudo systemctl daemon-reload
sudo systemctl enable --now portwatch
```

**6. Verifique o status e veja os logs:**

```bash
sudo systemctl status portwatch
sudo journalctl -u portwatch -f
```

**Comandos úteis:**

```bash
sudo systemctl restart portwatch        # reiniciar (ex.: após mudar o config)
sudo systemctl stop portwatch           # parar agora
sudo systemctl disable --now portwatch  # parar e desativar no boot
```

## Limpeza

```bash
make clean
```

## TODO

- [ ] Adicionar suporte a IPv6 (escuta dual-stack e reporte do endereço do cliente)
- [ ] Adicionar suporte a UDP (reportar IP/porta de origem via UDP)

## Licença

Este projeto está licenciado sob a licença MIT — consulte o arquivo [LICENSE](LICENSE).
