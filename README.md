# ExitIP

Português (Brasil) | [English](README.en.md)

Descubra **qual IP de saída** seu tráfego usa **para cada porta de destino** — útil em cenários de multi-WAN, policy routing (roteamento por porta/destino), NAT e firewalls, onde serviços tradicionais de "qual é meu IP" (que respondem só na 80/443 pelo caminho padrão) não mostram o caminho alternativo. O ExitIP é um servidor em C (sockets POSIX, `poll()`) que escuta em várias portas de teste ao mesmo tempo e devolve o IP de origem visto pelo servidor, além de uma porta de listagem que informa as portas ativas.

## Casos de uso

- Descobrir o IP de saída (egress) de um cliente atrás de NAT/CGNAT ou firewall.
- Verificar qual IP é usado quando o roteamento muda conforme a porta de destino (multi-WAN, policy routing, DNAT).
- Conferir como o NAT mapeia portas de origem (com `-s` ou `-j`).
- Testar se uma porta TCP está acessível e coletar IPs de origem para allowlists de firewall.

## Compilação

```bash
make                # gera exitip
sudo make install   # opcional: instala em /usr/local/bin/exitip
make clean          # remove arquivos de compilação
```

## Uso

As portas de teste devem ser passadas com `-p` ou por um arquivo `-c` (não os dois). As demais opções podem ser combinadas livremente:

```bash
exitip -p <ports> [-p <ports>...] [opções]
exitip -c <config_file> [opções]
```

Opções:

- `-p, --port <ports>`: portas de teste — única, separadas por vírgula ou intervalo (repetível; duplicatas ignoradas)
- `-c, --config <file>`: carrega portas de teste (e `list-port` opcional) de um arquivo de configuração
- `-l, --list-port <port>`: porta que lista as portas de teste configuradas (padrão: `65535`, sobrescreve o config)
- `-b, --bind <ip>`: endereço IPv4 local em que o servidor escuta (padrão: `0.0.0.0`, todas as interfaces)
- `-s, --source-port`: inclui a porta de origem do cliente no formato de texto puro (`ip:porta`)
- `-j, --json`: retorna as respostas em formato JSON
- `-q, --quiet`: modo silencioso — não grava log por conexão (mantém log de inicialização e erros)
- `-r, --rate-limit <n>`: limita conexões por IP cliente em uma janela de 60 segundos (`0` desativa; CLI sobrescreve o config)
- `-v, --version`: exibe a versão do programa
- `-h, --help`: exibe a ajuda

```bash
exitip -p 8080 -p 8081 -p 9000
exitip -p 8080,8081,9090
exitip -p 8080-8090
exitip -p 8080,9000-9010 -l 9999        # porta de listagem em 9999 em vez de 65535
exitip -p 8080,8081 -b 192.168.1.10     # escuta apenas na interface 192.168.1.10 (ex.: só uma WAN)
exitip -c /etc/exitip/exitip.conf -s    # carrega portas do config e inclui a porta de origem
```

### Arquivo de configuração

```ini
# Portas de teste: única, separadas por vírgula ou intervalos (uma entrada por linha)
8080,8081
9000-9005

# Porta de listagem opcional (porta única, padrão: 65535)
list-port 9999
```

Linhas em branco e comentários `#` são ignorados. Se `--list-port` também for passado na linha de comando, ele tem prioridade sobre o `list-port` do arquivo. As opções `-b`, `-s`, `-j` e `-r` podem ser passadas junto com `-c` (inclusive no `ExecStart` do systemd).

O arquivo também aceita `rate-limit N` e regras `allow IP` ou `allow CIDR`. Se existir pelo menos uma regra `allow`, somente clientes que correspondam a uma delas serão aceitos. Sem regras `allow`, todos os clientes são permitidos:

```ini
rate-limit 60
allow 192.168.1.0/24
allow 10.0.0.5
```

### Consultando a partir do cliente

O ExitIP detecta automaticamente se o cliente fala **TCP puro** ou **HTTP** na mesma porta (IPv4). Não precisa escolher um modo no servidor:

**TCP puro (`nc` ou `telnet`):**

```bash
nc 192.168.1.10 8080    # porta de teste -> saída: 203.0.113.10
nc 192.168.1.10 65535   # porta de listagem -> saída: 8080,8081,9000
```

- Com `-s`, a porta de teste responde `ip:porta` (ex.: `203.0.113.10:51234`).
- Com `-j`, a porta de teste responde `{"ip":"203.0.113.10","sport":51234,"dport":8080}` e a porta de listagem responde `{"ports":[8080,8081,9000]}`.

**HTTP (`curl` ou navegador):**

```bash
curl http://192.168.1.10:8080/     # HTTP/1.1 200 OK, Content-Type: text/plain -> corpo: seu IP
curl http://192.168.1.10:65535/    # na porta de listagem -> corpo: lista de portas
```

Ou abra `http://192.168.1.10:8080/` direto no navegador. Requisições HTTP recebem `200 OK` com `Content-Type: text/plain` (ou `application/json` quando `-j` está ativo).

Observação: se a porta de listagem for igual a uma porta de teste, conectar nela devolve a lista de portas em vez do IP do cliente.

## Testes

Requer Python 3 (apenas biblioteca padrão, sem pacotes extras):

```bash
make test
```

Os testes sobem o servidor em portas livres escolhidas automaticamente (sem conflitar com serviços em uso) e validam parsing de `-p` (listas/intervalos/duplicatas), `-c`, precedência de `list-port`, `-b`/`--bind`, `-s`, `-j`, `-q`/`--quiet`, `--rate-limit`, ACL por IPv4/CIDR, TCP puro, HTTP (`GET`/`HEAD`), coexistência TCP/HTTP, encerramento limpo de conexão (sem TCP RST) e casos de erro na linha de comando e no config.

Além disso, o GitHub Actions (`.github/workflows/ci.yml`) compila com `-Werror` e roda `make test` em cada push e pull request — uma vez normal e outra com AddressSanitizer + UndefinedBehaviorSanitizer.

## Executar como serviço (systemd)

Sem `-p` e sem `-c`, o ExitIP carrega automaticamente `/etc/exitip/exitip.conf`. `exitip.service.example` usa esse comportamento. `exitip.conf.example` serve como configuração inicial:

```bash
# 1. Instalar o binário
sudo make install

# 2. Instalar a unit do systemd
sudo cp exitip.service.example /etc/systemd/system/exitip.service

# 3. Instalar o arquivo de configuração
sudo mkdir -p /etc/exitip
sudo cp exitip.conf.example /etc/exitip/exitip.conf

# 4. Editar as portas no config
sudoedit /etc/exitip/exitip.conf

# 5. Habilitar e iniciar
sudo systemctl daemon-reload
sudo systemctl enable --now exitip

# 6. Verificar status e logs
sudo systemctl status exitip
sudo journalctl -u exitip -f
```

Após editar o config, aplique sem interromper o serviço com `sudo systemctl reload exitip`. Se a unit mudou, use `sudo systemctl daemon-reload`. Para usar opções extras como `-b`, `-s`, `-j`, `-q` ou `-r` (reduz volume de logs e conexões em servidores expostos), adicione-as ao `ExecStart` em `/etc/systemd/system/exitip.service`.

O reload via `SIGHUP` reabre as portas e atualiza `list-port`, `rate-limit` e regras `allow`. Se o novo arquivo for inválido ou alguma nova porta não puder ser aberta, a configuração atual permanece ativa.

## TODO / Roadmap

A lista de tarefas futuras e ideias do projeto está centralizada em [IDEAS.md](IDEAS.md).

## Licença

MIT — consulte [LICENSE](LICENSE).
