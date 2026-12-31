# PortWatch

[English](README.md) | Português (Brasil)

Um servidor TCP simples em C (sockets POSIX, `poll()`) que responde com o endereço IP do cliente. Escuta em várias portas de teste ao mesmo tempo e também em uma porta de listagem que devolve as portas de teste disponíveis.

## Casos de uso

- Descobrir o IP de saída (egress) de um cliente atrás de NAT ou firewall.
- Verificar qual IP é usado quando o roteamento muda conforme a porta de destino (multi-WAN, policy routing).
- Testar se uma porta TCP está acessível e coletar IPs de origem para allowlists de firewall.

## Compilação

```bash
make                # gera ./pw
sudo make install   # opcional: instala em /usr/local/bin/pw
make clean          # remove arquivos de compilação
```

## Uso

```bash
./pw [options] <ports...>
```

Opções:

- `-c, --config <file>`: carrega portas (e `list-port` opcional) de um arquivo de configuração
- `-l, --list-port <port>`: porta que lista as portas de teste configuradas (padrão: `65535`)
- `-h, --help`: exibe a ajuda

As portas de teste aceitam portas únicas, listas separadas por vírgula e intervalos. Duplicatas são ignoradas.

```bash
./pw 8080 8081 9000
./pw 8080,8081,9090
./pw 8080-8090
./pw 8080,9000-9010 10000 -l 9999   # porta de listagem em 9999 em vez de 65535
```

### Arquivo de configuração

```ini
# Portas de teste: única, separadas por vírgula ou intervalos (uma entrada por linha)
8080,8081
9000-9005

# Porta de listagem opcional (padrão: 65535)
list-port 9999
```

- Linhas em branco e comentários `#` são ignorados. `list-port=9999` e `--list-port 9999` também funcionam.
- `list-port` deve ser uma única porta. `--list-port` na linha de comando tem prioridade sobre o arquivo.

### Consultando a partir do cliente

Use `nc` (ou `telnet`) para consultar o servidor:

```bash
nc 192.168.1.10 65535   # porta de listagem -> saída: 8080,8081,9000 (para ./pw 8080 8081 9000)
nc 192.168.1.10 8080    # porta de teste -> saída: seu IP de saída visto pelo servidor
```

Observação: se a porta de listagem for igual a uma porta de teste, conectar nela devolve a lista de portas em vez do IP do cliente.

## Executar como serviço (systemd)

Os arquivos `portwatch.service.example` e `portwatch.conf.example` são fornecidos como base:

```bash
# 1. Instalar o binário
sudo make install

# 2. Instalar a unit do systemd
sudo cp portwatch.service.example /etc/systemd/system/portwatch.service

# 3. (Opcional) Instalar o arquivo de configuração (necessário se ExecStart usar -c)
sudo mkdir -p /etc/portwatch
sudo cp portwatch.conf.example /etc/portwatch/portwatch.conf

# 4. Revisar as portas e o ExecStart na unit
sudoedit /etc/systemd/system/portwatch.service

# 5. Habilitar e iniciar
sudo systemctl daemon-reload
sudo systemctl enable --now portwatch

# 6. Verificar status e logs
sudo systemctl status portwatch
sudo journalctl -u portwatch -f
```

Após alterar o config ou a unit, execute `sudo systemctl restart portwatch` (e `sudo systemctl daemon-reload` se mudou a unit).

## TODO

- [ ] Suporte a IPv6
- [ ] Suporte a UDP

## Licença

MIT — consulte [LICENSE](LICENSE).
