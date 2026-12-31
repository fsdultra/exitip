# Roadmap e Ideias (TODO) do PortWatch

Este arquivo é a lista única de tarefas futuras e ideias do projeto. Os itens com `- [ ]` são tarefas planejadas que podem ser marcadas conforme forem concluídas.

A filosofia do PortWatch é ser uma ferramenta pequena, simples e confiável para **descobrir o IP de saída por destino/porta** e diagnosticar NAT, firewall e roteamento. As ideias estão agrupadas por prioridade, respeitando esse foco minimalista.

## 1. Curto prazo — maiores ganhos diretos

- [ ] **Suporte a HTTP completo**
  - Responder HTTP `200 OK` com `Content-Type: text/plain` (`GET /` devolve o IP do cliente; `GET /ports` devolve a lista de portas disponíveis, podendo complementar ou substituir a `list-port` dedicada).
  - Funciona com `curl` comum (sem precisar `--http0.9`), navegadores, health checks de load balancers (AWS, Cloudflare, HAProxy) e redes corporativas que só liberam tráfego HTTP.

- [ ] **Informar também a porta de origem (`IP:porta`)**
  - Além do IP do cliente, mostrar a porta de origem usada na conexão (por padrão ou via flag/formato opcional).
  - Atrás de CGNAT ou NAT, a porta de origem também é alterada e revela como o NAT está mapeando as conexões.

- [ ] **Escolher IP/interface de escuta (`-b` / `--bind <ip>`)**
  - Hoje o servidor escuta em `0.0.0.0` (todas as interfaces). Adicionar opção para definir o IP local de bind (ou por entrada no config, como `IP:porta`).
  - Permite expor portas de teste apenas na rede interna ou apenas em uma WAN específica de um servidor multi-WAN, sem abrir para todas as interfaces públicas.

- [ ] **Recarregar configuração sem reiniciar (`SIGHUP`)**
  - Tratar `SIGHUP` relendo o arquivo passado em `-c` e ajustando portas e `list-port`.
  - Permite `sudo systemctl reload portwatch` sem derrubar o processo (sem `ExecReload=`, o systemd já envia `SIGHUP` ao processo principal por padrão).

- [ ] **Carregar configuração padrão quando rodar sem argumentos**
  - Se executado sem `-p` e sem `-c`, tentar carregar `/etc/portwatch/portwatch.conf` (com erro claro se o arquivo não existir).
  - Padroniza a instalação e simplifica o `ExecStart` da unit do systemd.

## 2. Médio prazo — protocolos, rede e segurança

- [ ] **Suporte a IPv6 / dual-stack**
  - Escutar em IPv6 (`AF_INET6`) e informar o endereço IPv6 do cliente, usando estruturas compatíveis (`sockaddr_storage`).
  - Pode funcionar em modo dual-stack (mesmo socket recebendo IPv4 e IPv6) ou com sockets separados por família.

- [ ] **Suporte a UDP com IP e porta de origem**
  - Escutar em portas UDP e responder com o IP (e idealmente a porta) de origem visto pelo servidor.
  - Essencial para testar NAT de UDP (VoIP, QUIC, VPNs, jogos), onde o mapeamento de portas do NAT costuma ser diferente do TCP.

- [ ] **Suporte a HTTPS / TLS**
  - Servir a resposta também sob TLS (ex.: OpenSSL ou mbedTLS), diretamente ou documentado atrás de um reverse proxy (nginx/Caddy).
  - Muitas redes corporativas, hotéis e aeroportos só permitem saída em TCP 443 com TLS; também ajuda a testar inspeção de tráfego (SNI/DPI).

- [ ] **Proteções básicas para exposição pública na internet**
  - **Rate limit simples por IP de origem:** limitar conexões por minuto por IP cliente, protegendo CPU e evitando inundação de logs de scanners/bots.
  - **ACL de clientes no config:** diretiva como `allow 10.0.0.0/8` (CIDRs/IPs permitidos), respondendo apenas a clientes conhecidos.

- [ ] **Saída em JSON (opcional)**
  - Flag como `-j`/`--json` (ou endpoint `/json` em modo HTTP) retornando dados estruturados, ex.: `{"ip":"203.0.113.10","sport":51234,"dport":8080}`.
  - Facilita consumo por scripts de automação sem precisar fazer parsing de texto.

## 3. Projeto open-source, distribuição e manutenção

- [ ] **Testes automatizados (`make test`) + CI no GitHub Actions**
  - Script de testes (bash ou Python) iniciando o servidor em portas altas livres e validando `-p` (listas/intervalos/duplicatas), `-c`, `list-port`, resposta de IP e casos de erro.
  - GitHub Actions rodando `make` (com `-Werror` e/ou ASan/UBSan) e `make test` em cada push e pull request.

- [ ] **Releases com binário pronto e/ou pacote `.deb`**
  - Anexar nas GitHub Releases um binário pré-compilado (ex.: `pw-linux-amd64`, estático ou compatível com distros comuns) para quem não tem `gcc` no servidor.
  - Suporte a gerar pacote `.deb` para instalação via `dpkg -i` / `apt` em Debian/Ubuntu.

- [ ] **Métricas no estilo Prometheus (`/metrics`)**
  - Se o suporte a HTTP for implementado, expor `/metrics` com contadores simples (conexões totais, conexões por porta, uptime) para integração com Prometheus/Grafana.

- [ ] **Man page (`pw.1`) e documentação de troubleshooting**
  - Man page instalável com `make install` (em `$(PREFIX)/share/man/man1`).
  - Seção de resolução de problemas no README cobrindo:
    - Liberação de portas em firewalls (`nftables`, `ufw`).
    - Portas privilegiadas `< 1024` sem root (`setcap 'cap_net_bind_service=+ep'` no binário ou `AmbientCapabilities` no systemd).
    - Limites de arquivos abertos (`ulimit -n` / `LimitNOFILE=`) para grandes intervalos de portas.
    - Erros comuns (`bind: Address already in use`).

## O que evitar adicionar (para manter o projeto simples)

- **Modo cliente embutido no próprio `pw`:** `nc` e `curl` já fazem esse papel muito bem sem inchar o código.
- **Daemonização própria (`fork` para background, gerenciamento manual de PID file):** o systemd (ou outro supervisor) já resolve isso de forma padrão e mais robusta.
- **Dashboard web ou interface gráfica embutida:** desviaria do foco de ferramenta leve de linha de comando.
