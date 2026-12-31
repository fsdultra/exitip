# PortWatch

Português (Brasil) | [English](README.en.md)

Um servidor TCP simples em C (sockets POSIX, `poll()`) que responde com o endereço IP do cliente. Escuta em várias portas de teste ao mesmo tempo e também em uma porta de listagem que devolve as portas de teste disponíveis.

## Casos de uso

- Descobrir o IP de saída (egress) de um cliente atrás de NAT ou firewall.
- Verificar qual IP é usado quando o roteamento muda conforme a porta de destino (multi-WAN, policy routing).
- Testar se uma porta TCP está acessível e coletar IPs de origem para allowlists de firewall.

## Compilação

```bash
make                # gera pw
sudo make install   # opcional: instala em /usr/local/bin/pw
make clean          # remove arquivos de compilação
```

## Uso

As portas de teste devem ser passadas com `-p` ou por um arquivo `-c` (não os dois):

```bash
pw -p <ports> [-p <ports>...] [-l <list_port>]
pw -c <config_file> [-l <list_port>]
```

Opções:

- `-p, --port <ports>`: portas de teste — única, separadas por vírgula ou intervalo (repetível; duplicatas ignoradas)
- `-c, --config <file>`: carrega portas de teste (e `list-port` opcional) de um arquivo de configuração
- `-l, --list-port <port>`: porta que lista as portas de teste configuradas (padrão: `65535`, sobrescreve o config)
- `-v, --version`: exibe a versão do programa
- `-h, --help`: exibe a ajuda

```bash
pw -p 8080 -p 8081 -p 9000
pw -p 8080,8081,9090
pw -p 8080-8090
pw -p 8080,9000-9010 -l 9999            # porta de listagem em 9999 em vez de 65535
pw -c /etc/portwatch/portwatch.conf
```

### Arquivo de configuração

```ini
# Portas de teste: única, separadas por vírgula ou intervalos (uma entrada por linha)
8080,8081
9000-9005

# Porta de listagem opcional (porta única, padrão: 65535)
list-port 9999
```

Linhas em branco e comentários `#` são ignorados. Se `--list-port` também for passado na linha de comando, ele tem prioridade sobre o `list-port` do arquivo.

### Consultando a partir do cliente

Use `nc` (ou `telnet`) para consultar o servidor:

```bash
nc 192.168.1.10 65535   # porta de listagem -> saída: 8080,8081,9000 (para pw -p 8080 -p 8081 -p 9000)
nc 192.168.1.10 8080    # porta de teste -> saída: seu IP de saída visto pelo servidor
```

Observação: se a porta de listagem for igual a uma porta de teste, conectar nela devolve a lista de portas em vez do IP do cliente.

O protocolo é TCP puro (IPv4), não HTTP: prefira `nc` ou `telnet`. O `curl` comum falha com "Received HTTP/0.9"; se usar `curl`, passe `--http0.9` (`curl --http0.9 http://192.168.1.10:8080`).

## Executar como serviço (systemd)

`portwatch.service.example` executa `pw -c /etc/portwatch/portwatch.conf` por padrão. `portwatch.conf.example` serve como configuração inicial:

```bash
# 1. Instalar o binário
sudo make install

# 2. Instalar a unit do systemd
sudo cp portwatch.service.example /etc/systemd/system/portwatch.service

# 3. Instalar o arquivo de configuração
sudo mkdir -p /etc/portwatch
sudo cp portwatch.conf.example /etc/portwatch/portwatch.conf

# 4. Editar as portas no config (ou editar o ExecStart na unit para usar -p em vez de -c)
sudoedit /etc/portwatch/portwatch.conf

# 5. Habilitar e iniciar
sudo systemctl daemon-reload
sudo systemctl enable --now portwatch

# 6. Verificar status e logs
sudo systemctl status portwatch
sudo journalctl -u portwatch -f
```

Após editar o config ou a unit, execute `sudo systemctl restart portwatch` (e `sudo systemctl daemon-reload` se a unit mudou).

## TODO / Roadmap

A lista de tarefas futuras e ideias do projeto está centralizada em [IDEAS.md](IDEAS.md).

## Licença

MIT — consulte [LICENSE](LICENSE).
