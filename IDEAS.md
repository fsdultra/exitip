# Roadmap e Ideias (TODO) do ExitIP

Este arquivo é a lista única de tarefas futuras e ideias do projeto. Os itens com `- [ ]` são tarefas planejadas e os marcados com `- [x]` já foram implementados (pode apagá-los quando quiser limpar o histórico).

A filosofia do ExitIP é ser uma ferramenta pequena, simples e confiável para **descobrir o IP de saída por destino/porta** e diagnosticar NAT, firewall e roteamento. As ideias estão agrupadas por prioridade, respeitando esse foco minimalista.

## 1. Curto prazo — maiores ganhos diretos

- [x] **Suporte básico a HTTP (auto-detectado)**
  - Implementado: o servidor detecta requisições HTTP (`GET`, `HEAD` etc.) na própria porta TCP e responde `200 OK` com `Content-Type: text/plain` (`application/json` quando `-j` está ativo). Nas portas de teste devolve o IP; na porta de listagem devolve a lista de portas.
  - Funciona com `curl` comum (sem `--http0.9`), navegadores e health checks HTTP, mantendo `nc` funcionando como antes.

- [x] **Informar também a porta de origem (`IP:porta`)**
  - Implementado: flag `-s` / `--source-port` inclui a porta de origem no texto puro (`ip:porta`); no modo JSON ela já vem no campo `sport`.

- [x] **Escolher IP/interface de escuta (`-b` / `--bind <ip>`)**
  - Implementado: `-b` / `--bind` aceita um endereço IPv4 (padrão `0.0.0.0`), permitindo restringir o serviço a uma interface ou WAN específica.

- [ ] **Recarregar configuração sem reiniciar (`SIGHUP`)**
  - Tratar `SIGHUP` relendo o arquivo passado em `-c` e ajustando portas e `list-port`.
  - Permite `sudo systemctl reload exitip` sem derrubar o processo (sem `ExecReload=`, o systemd já envia `SIGHUP` ao processo principal por padrão).

- [ ] **Carregar configuração padrão quando rodar sem argumentos**
  - Se executado sem `-p` e sem `-c`, tentar carregar `/etc/exitip/exitip.conf` (com erro claro se o arquivo não existir).
  - Padroniza a instalação e simplifica o `ExecStart` da unit do systemd.

## 2. Médio prazo — protocolos, rede e segurança

- [ ] **Suporte a IPv6 / dual-stack**
  - Escutar em IPv6 (`AF_INET6`) e informar o endereço IPv6 do cliente, usando estruturas compatíveis (`sockaddr_storage`).
  - Pode funcionar em modo dual-stack (mesmo socket recebendo IPv4 e IPv6) ou com sockets separados por família. Incluiria aceitar endereços IPv6 em `-b`/`--bind`.

- [ ] **Suporte a UDP com IP e porta de origem**
  - Escutar em portas UDP e responder com o IP (e idealmente a porta) de origem visto pelo servidor.
  - Essencial para testar NAT de UDP (VoIP, QUIC, VPNs, jogos), onde o mapeamento de portas do NAT costuma ser diferente do TCP.

- [ ] **Suporte a HTTPS / TLS**
  - Servir a resposta também sob TLS (ex.: OpenSSL ou mbedTLS), diretamente ou documentado atrás de um reverse proxy (nginx/Caddy).
  - Muitas redes corporativas, hotéis e aeroportos só permitem saída em TCP 443 com TLS; também ajuda a testar inspeção de tráfego (SNI/DPI).

- [ ] **Proteções básicas para exposição pública na internet**
  - Já mitigado parcialmente: `-q`/`--quiet` desliga o log por conexão (evitando inundação no journald) e o backlog de escuta já é 512.
  - **Rate limit simples por IP de origem:** limitar conexões por minuto por IP cliente, protegendo CPU.
  - **ACL de clientes no config:** diretiva como `allow 10.0.0.0/8` (CIDRs/IPs permitidos), respondendo apenas a clientes conhecidos.

- [x] **Saída em JSON (opcional)**
  - Implementado: `-j` / `--json` retorna `{"ip":"...","sport":...,"dport":...}` nas portas de teste e `{"ports":[...]}` na porta de listagem (tanto em TCP puro quanto em HTTP, com `Content-Type: application/json`).

## 3. Projeto open-source, distribuição e manutenção

- [x] **Testes automatizados (`make test`)**
  - Implementado: `tests/test_pw.py` (Python 3, apenas stdlib) integrado ao alvo `make test`, cobrindo CLI, config, portas, TCP puro, HTTP, `-b`, `-s`, `-j` e encerramento limpo de conexão.

- [x] **CI no GitHub Actions**
  - Implementado em `.github/workflows/ci.yml`: roda a cada push, pull request ou disparo manual com 2 jobs — build com `-Werror` + `make test`, e build com ASan/UBSan + `make test`.

- [ ] **Gerar artefatos de release automaticamente no CI**
  - Complemento futuro do CI: anexar binários compilados (e/ou pacote `.deb`) automaticamente ao criar tags de release.

- [ ] **Releases com binário pronto e/ou pacote `.deb`**
  - Anexar nas GitHub Releases um binário pré-compilado (ex.: `exitip-linux-amd64`, estático ou compatível com distros comuns) para quem não tem `gcc` no servidor.
  - Suporte a gerar pacote `.deb` para instalação via `dpkg -i` / `apt` em Debian/Ubuntu.

- [ ] **Métricas no estilo Prometheus (`/metrics`)**
  - Como HTTP já é suportado, é possível expor `/metrics` com contadores simples (conexões totais, conexões por porta, uptime) para integração com Prometheus/Grafana.

- [ ] **Man page (`exitip.1`) e documentação de troubleshooting**
  - Man page instalável com `make install` (em `$(PREFIX)/share/man/man1`).
  - Seção de resolução de problemas no README cobrindo:
    - Liberação de portas em firewalls (`nftables`, `ufw`).
    - Portas privilegiadas `< 1024` sem root (`setcap 'cap_net_bind_service=+ep'` no binário ou `AmbientCapabilities` no systemd).
    - Limites de arquivos abertos (`ulimit -n` / `LimitNOFILE=`) para grandes intervalos de portas.
    - Erros comuns (`bind: Address already in use`).

## O que evitar adicionar (para manter o projeto simples)

- **Modo cliente embutido no próprio `exitip`:** `nc` e `curl` já fazem esse papel muito bem sem inchar o código.
- **Daemonização própria (`fork` para background, gerenciamento manual de PID file):** o systemd (ou outro supervisor) já resolve isso de forma padrão e mais robusta.
- **Dashboard web ou interface gráfica embutida:** desviaria do foco de ferramenta leve de linha de comando.
