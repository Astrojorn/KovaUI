# KovaUI — histórico, roteiro até 1.0 e comparações

Atualização: 31 de dezembro de 2026. Roteiro técnico do projeto, não promessa de prazo ou de compatibilidade. **Objetivo:** criar uma biblioteca nativa de interface para Kova, acelerada por GPU, leve em repouso e capaz de servir como candidata a substituir partes do frontend WebView do Anvil Space, após validação objetiva. Não é uma engine web, nem uma migração do Anvil já efetuada.

## 1. Estado atual e como testar

**Checkpoint local 0.36.0 + Unreleased KUI-28 (6e17749): Kova check + C17 compile e QA nativa de dois HWND ocultos.** Cursor por janela, WM_SETCURSOR só no cliente, 10 formas padrão, sem hooks/input/foco global. Nenhum novo teste de modelo; KUI-27 3/3 focais de165 cadastrados, KUI-26 Menu/MenuItem 2/2 e COM hidden real, último integral KUI-22 155/155 preservados. PKMS Space picker/naming KUI-27 check/build + 2/2 focais. GUI visível/Narrator/cliente externo pendentes. Não é release 0.37 nem publicação. [Painel](../painel-tecnico/index.html), [Estado](DESENVOLVIMENTO.md), [Validação](VALIDATION-UNRELEASED.md).

**v0.34.0: feedback dos pilotos reais integrado.** O marco v0.33 continua como base comparativa; renderização em HWND emprestado e texto centralizado foram adicionados. Ver [achados](UPSTREAM-PILOTS.md).

**v0.33.0: base gráfica 2D Windows consolidada e workbench funcional para protótipos de aplicações reais.** O ciclo 0.26–0.33 implementou primitivas, composição, layouts, splitters, abas empilhadas, popups, tabelas virtuais, formulários, modais, diálogos e workspace local. 112 testes de modelo e as regressões nativas/GUI passaram. A [comparação pareada](TAURI-COMPARISON.md) mostrou a vantagem no cenário simples avaliado. A maturidade de produto continua dependente de semântica UIA mais completa, IME/clipboard real e equivalência no fluxo do Anvil.

- Linguagem e lógica: Kova 0.3.3 (28519f4115b5); camada nativa C com ABI pequena para Win32, Direct2D e DirectWrite; WIC para imagens, UI Automation e IMM32.
- Plataforma efetivamente testada: Windows 11 x64. GPU Radeon RX 9060 XT, Ryzen 7 5700X, 16 threads, 16 GiB, 144 DPI, monitor 180 Hz.
- Sem WebView, Chromium, Electron, servidor em segundo plano, rede ou elevação de privilégio em runtime. Renderização por invalidação, com agendamento one-shot apenas quando necessário.
- Licença do projeto: MIT. v0.1.0 e v0.33.0 publicadas como pré-release no [GitHub do projeto](https://github.com/Astrojorn/KovaUI); v0.34.0–v0.36.0 são checkpoints locais. Releases intermediárias 0.22–0.24 são checkpoints, não ZIPs publicados.
- Documento: 1 MiB de conteúdo UTF-8, 1.024 blocos, 4.096 bytes/bloco; visualização virtualizada em até 80 segmentos; histórico compartilhado 512 KiB de payload/64 entradas. KUIDOC1 persiste texto, estilos e separadores de forma canônica.
- Para testar a versão final deste ciclo: `dist/v0.36.0/document.exe ou dist/v0.36.0/toolkit.exe`, ou `document.exe --clipboard-local --file "amostra.kuidoc"` em arquivo descartável. O modo local é privado ao processo; não usa clipboard real.
- `build.ps1` e `test.ps1` reproduzem builds/QA com toolchain Kova e LLVM-MinGW. Ver também [API](API.md), [Documento](DOCUMENT.md), [Componentes](COMPONENTS.md), [Canvas](CANVAS.md), [Recursos](RESOURCES.md), [Windows](WINDOWS.md), [Changelog](../CHANGELOG.md) e [SPEC](../SPEC.md).

## 2. Histórico de todo o desenvolvimento

| Versão | Marco entregue | Evidência e consequência |
|---|---|---|
| 0.1 | Fundamento Win32/D2D/DWrite, galeria de 10 mil itens virtualizados | 5 testes; publicação experimental; desenho por evento. |
| 0.2 | Layouts, temas, controles, foco e navegação por teclado | 13 testes, API reutilizável e consumidor externo. |
| 0.3 | Editor nativo de uma linha, Unicode, seleção, undo, clipboard/IME experimental | 23 testes; sem promessa de IME integral. |
| 0.4 | Canvas GPU, câmera, zoom/pan, arraste, resize e imagens | 29 testes; 10 mil cards, descarte de recursos. |
| 0.5 | Até oito janelas, menus e UI Automation inicial | 30 testes; recursos de imagem compartilhados. |
| 0.6 | Benchmark reproduzível CPU/RAM/GPU/VRAM/latência | Três séries com 10 mil cards; 30 testes. |
| 0.7 | Índice espacial AABB e cache DirectWrite | 34 testes e 10 equivalências de pixels; CPU densa 3,01% → 2,23% no cenário medido. |
| 0.8 | Recuperação de dispositivo, minimização e estabilidade | 1.160 ciclos em 120 s sem falha observada; não é prova de zero leaks. |
| 0.9 | Perfil de commit mimalloc e scheduler one-shot | 35 testes; 2.177 ciclos em 240 s; commit inicial 66,20 → 36,99 MiB com perfil opt-in, RAM não necessariamente menor. |
| 0.10 | Editor multilinha e ValuePattern opt-in | 39 testes; scroll e CRLF. |
| 0.11 | Quebra automática, seleção por arraste e TextPattern de leitura | 41 testes; revogação de ranges antigos. |
| 0.12 | Geometria TextPattern, seleção/scroll via UIA, notificações | Windows QA externo; fila limitada e segurança de identidade/revisão. |
| 0.13 | Palavra Unicode e estilos B/I/U, UIA Format, codec clipboard | Texto rico por grafema; testes de layout nativo. |
| 0.14 | Documento rico segmentado e armazenamento KUIDOC1 | Limites de arquivo, carga estrita e save atômico. |
| 0.15 | Histórico incremental, save streaming e navegador de blocos | 1 MiB/256 blocos; evita snapshots completos em pequenas edições. |
| 0.16 | Seleção global, edição/split/merge e separadores lógicos | 61 testes; operações atômicas dentro do limite de histórico. |
| 0.17 | Documento contínuo virtualizado e seleção por ponteiro | 66 testes; geometria sob demanda e 1.000 blocos na QA. |
| 0.18 | Movimento vertical visual e autoscroll de borda | 69 testes; timer one-shot apenas no arraste capturado. |
| 0.19 | Formatação global e histórico de três planos de bits | 75 testes; 384 KiB para formatar 1 MiB, toggle misto e notificações UIA. |
| 0.20 | Clipboard rico estruturado, cut/paste transacional | 82 testes; copy de 1 MiB, roundtrip de 64 KiB. |
| 0.21 | Histórico estrutural compacto (pacotes RLE/literal) | 84 testes; 1 MiB repetitivo cut/paste e undo/redo exatos; 66.564 bytes nas duas entradas. |
| 0.22 | Busca global KMP, grafemas e separadores lógicos | 87 testes; origem/retorno direcionais, wrap opcional; modelo sem efeito colateral. |
| 0.23 | Find next/prev na interface, F3/Shift+F3, projeção visual | 88 testes; QA real incluindo bloco vazio e seleção reversa. |
| 0.24 | Substituição de ocorrência selecionada, com estilo | 90 testes; QA real de seleção obsoleta, no-op, exclusão, undo/redo e persistência. |
| 0.25 | Substituição em lote atômica | 94 testes de modelo; resultados nativos e de desempenho em [VALIDATION-0.25.0](VALIDATION-0.25.0.md). |
| 0.26 | Primitivas nativas ARGB, paths, gradientes e clipping seguro | 95 testes e pixels reais de composição/clip. |
| 0.27 | Matriz afim, composição e imagem recortada | 97 testes e pixels reais de transformação e opacidade. |
| 0.28 | Tracks com min/preferred/max, grid e splitter | 101 testes, UIA e arraste/resize reais. |
| 0.29 | Abas empilhadas e popup persistente | 104 testes; uma pilha de 11 abre sem mudar aba e fica aberta. |
| 0.30 | Tabela virtual e scrollbar capturada | 107 testes, 10.000 linhas na GUI, até 1M no modelo. |
| 0.31 | Combobox, slider e confirmação modal | 110 testes e isolação de ações/UIA no modal. |
| 0.32 | Workspace atômico e diálogos de arquivo | 112 testes, abertura/gravação/cancelamento reais e proteção de inválido. |
| 0.33 | Consolidação e fixture de comparação Tauri | Ver relatório e testes do ciclo. |
| 0.34 | Correções dos pilotos reais Órbita e PKMS 2 | Janela Win32 render-only, texto de controles sem corte; [evidência](UPSTREAM-PILOTS.md). |
| 0.35 | Fechamento cancelável de janela | Solicitação com ID/serial, cancelamento, aceite e proteção contra confirmação obsoleta. |
| 0.36 | Atualização de imagens dinâmicas | RGBA/BGRA, revisão por textura e upload reutilizado, recuperação e contadores. |
| 0.36 + Unreleased | KUI-09–14: controles e interações reais de Canvas | 115→133 testes; custom paint, texto literal centrado, hover, duplo clique, multi-selection, visibility buffer. |
| Unreleased | KUI-15–18: rich spans, status UIA, labels compactos, Alt/cancel | 136→138→140→144 testes; WIC offscreen, provider/COM histórico, rollback da geometria e oito máscaras. |

As notas detalhadas por versão estão nos arquivos `VALIDATION*.md`. Os CSV/JSON brutos ficam em [benchmarks](benchmarks/). Resultados são do cenário/hardware indicado, não estimativas para todos os computadores. 0% medido significa abaixo da resolução da amostra, não inexistência de custo.


## 3. Cinco passos deste ciclo (0.21–0.25)

1. Compactação sem perdas do histórico de operações grandes, mantendo limites e arquivo KUIDOC1.
2. Busca exata global case-sensitive em texto UTF-8, com separadores e limites de grafema.
3. Navegação nativa por resultados, inclusive dentro de um bloco e ao cruzar blocos; query de campo de uma linha admite `\n` e `\\`.
4. Replace de seleção exata, rejeitando seleção obsoleta/mismatched, com estilo herdado do primeiro grafema e no-op quando texto é igual.
5. Replace all com máximo explícito de 4.096 ocorrências não sobrepostas no documento original, um único undo e rejeição sem mudança parcial quando limites de bloco, tamanho ou histórico forem excedidos.

### Decisões e limitações importantes

- A compactação não torna qualquer 1 MiB editável no histórico. Texto sem sequências repetidas pode exceder o cap, e será recusado. Os pacotes são internos e não mudam a persistência. O contador mede payload, não alocações transitórias nem RAM do processo.
- A busca é exata (sem case-folding, regex ou normalização canônica). Busca global com UIA ainda não implica TextPattern global: a UI expõe apenas o bloco ativo visível.
- Replace all não busca no texto recém-inserido e não divide blocos implicitamente. Se a operação inteira for grande demais, ela é recusada com o documento/redo preservados.
- O clipboard real foi tentado exclusivamente em WindowStation privada; Windows negou criação (erro 5). Codec UTF-8/UTF-16, rich framing e GUI local validados; interoperabilidade real e IME completa continuam pendentes.
- Não instalar linguagem/toolchain atualizada diretamente em outros projetos. Fixar a versão da Kova e medir regressões antes de atualizar.

## 4. Roadmap provável até uma versão 1.0

A numeração na tabela a seguir é histórica/indicativa de planejamento, não o mapa de releases entregues. Alguns ciclos 0.35–0.36 tiveram escopo diferente; o estado confirmado está na seção 2 e no painel.

A ordem abaixo foi repriorizada após fechar a base de gráficos e o workbench Windows v0.26–0.32; os números são apenas propostas e podem mudar com os resultados. "Fim" significa um lançamento 1.0 utilizável e sustentável, não fim da manutenção. Cada milestone precisa de aceite, regressões, métricas e documentação. Não há obrigação de usar uma versão para cada linha.

| Fase / proposta | Entrega | Critério objetivo de aceite |
|---|---|---|
| Próxima | Busca mais eficiente e UX | Cache invalidado por revisão; número de resultados, indicação de wrap, Escape/atalhos, sublinhado de pesquisa e comparação KMP fria/quente. Sem RAM fixa desnecessária. |
| 0.35 | Busca amigável a português/Unicode | Case-folding Unicode e opcionalmente equivalência de normalização; mapeamento exato para bytes/grafemas originais, testes PT-BR, turco, combinações, emoji. Sem cortar caracteres. |
| 0.36 | Edição rica ampliada | Estilo por parágrafos, fontes/tamanhos/cores e ranges, com versão de esquema e carga retrocompatível; sem ampliar cegamente bytes por caractere. |
| 0.37 | Acessibilidade global | TextPattern de documento inteiro paginado ou streaming, range/revision estável e seleção/scroll com UIA; Narrator real, controles nomeados e descritivos. Nenhuma exposição de campos não opt-in. |
| 0.38 | Texto internacional | IME real em japonês/chinês/coreano, bidi RTL, fallback de fontes, hit/caret por afinidade; teclado, clipboard Windows e acessibilidade em máquina/conta isolada. |
| 0.39 | Controles avançados e semântica UIA | Tree, tooltip, menus dinâmicos, adoção/validação externa do TabItem/SelectionItem já implementado em KUI-23, ExpandCollapse, RangeValue, Grid/Table/Scroll; completar acessibilidade dos controles já implementados. |
| 0.40 | Layout avançado | Árvore de layout, docking, reordenação e multi-grupo de tabs, layouts adaptativos além dos tracks/grid/splitter já implementados; testes de tamanho e DPI, zero overflow. |
| 0.41 | Canvas avançado | Hierarquia, agrupamento, z-order/camadas, múltipla seleção, snaps, conectores/paths e edição de objetos; 100k objetos com orçamento de latência. |
| 0.42 | Persistência de workspace de produção | Expandir KUIWORK1 para o estado completo do app, migração, backup, recovery de crash, autosave explícito e diário limitado; dados corruptos não sobrescrevem dados válidos. |
| 0.43 | Renderização e recursos | Dirty regions, cache de texto por orçamento, imagens grandes assíncronas, gráficos/clip e device loss; plotagem matched baseline, sem aumentar idle. |
| 0.44 | Eventos, tarefas e estado | API de mensagens e worker cooperativo sem bloquear owner thread, cancellation, limite em filas, timers opt-in e determinismo. |
| 0.45 | Usabilidade e integração Windows | DPI por monitor, multi-monitor, temas alto contraste, escala, janela/dialogs, drop de arquivo com consentimento, IME, clipboard real. |
| 0.46 | Compatibilidade com agentes | Elementos UIA estáveis, nomes e relações, menus persistentes, foco e feedback determinístico; medir tarefas Skydive e automação de UI, não inventar protocolo oficial. |
| 0.47 | Segurança e robustez | Fuzz/diferencial para codec, Unicode, fragmentos, UIA e limites; sanitizers no C, validação de ABI, testes de estresse e recuperação. |
| 0.48 | Contrato público estável e documentação | API guia, exemplos de terceiros, changelog, deprecation e regras SemVer; versão de compiler fixada e CI limpa. |
| 0.49 | Portabilidade (se desejada) | Abstrair backend sem contaminar API; Linux Wayland/X11 + wgpu/Vulkan, macOS Metal/CoreText, somente depois de builds e QA reais. Windows continua primeira classe. |
| 0.50 | Protótipo independente inspirado no Anvil | Galeria, cards, tab stacks, editor e workspace sintético com mesma semântica; sem alterar Anvil real. Comparação A/B funcional e de recursos. |
| 0.60 | Integração piloto em branch isolada | Adaptador de dados e componente sem risco de dados; medir frente WebView real, testes de migração/rollback e QA do usuário. |
| 0.70 | API e esquema candidatos estáveis | Testes de regressão, acessibilidade, internacionalização, performance em GPU fraca e memória limitada; zero falhas críticas abertas conhecidas. |
| 0.80 | Beta externa | Documentação, release artefacts com hashes/SBOM/licenças, CI Windows x64/ARM64 somente se validado, feedback e política de bug report. |
| 0.90 | Release candidate | Soak ≥ 24h, testes de carga/corrupção/recuperação, matriz DPI/GPU, acessibilidade e segurança, comparação revisada; sem breaking changes planejadas. |
| 1.0 | Release estável para escopo declarado | Checklist cumprido, APIs/versionamento previsíveis, suporte declarado honesto, métricas reproduzíveis e consumidores externos. Publicação somente autorizada. |

**Ordem sugerida:** consolidar busca/edição e acessibilidade antes de uma nova engine de renderização. Direct2D/DirectWrite já resolve boa parte do problema no Windows. Trocar para D3D12 customizado apenas se um perfil reproduzível comprovar ganho suficiente para justificar a complexidade. Linux/macOS são marcos separados, não pré-condição obrigatória se 1.0 for Windows-only.

## 5. Comparação técnica de arquiteturas

Fontes oficiais consultadas em 30/12/2026: [GPUI](https://gpui.rs/), [GPUI exemplos/backends](https://gpui.rs/examples/patterns/), [Blood UI](https://github.com/anomalyco/blood/blob/dev/README.md), [Blood Windows](https://github.com/anomalyco/blood/blob/dev/docs/windows-bootstrap.md), [Tauri arquitetura](https://v2.tauri.app/concept/architecture/), [Slint](https://docs.rs/crate/slint/latest). Quadro arquitetural, não benchmark.

| Critério | KovaUI | GPUI | Blood UI | Tauri | Slint |
|---|---|---|---|---|---|
| Modelo | Kova + adaptador C | Rust + árvore de elementos | Blood + pacote ui | Rust + frontend HTML/JS | DSL declarativa + Rust/C++ etc. |
| Windows | D2D/DWrite/hardware | DirectX 11 | D3D12/DirectWrite | WebView2 do sistema | Renderers diferentes por configuração |
| WebView como UI principal | Não | Não | Não na UI desktop | Sim | Não no desktop nativo |
| Acessibilidade | UIA própria, parcial | AccessKit e semântica | Backend Windows/A11y, experimental | DOM + acessibilidade WebView | Semântica do toolkit, testar por backend |
| Outros SO | Planejado, não validado | Plataformas desktop anunciadas | Backends nativos, Windows experimental | Ecossistema multiplataforma | Desktop, mobile e embedded em escopos suportados |
| Maturidade relativa | Preview local e escopo pequeno | Utilizado por Zed, ecossistema Rust | Linguagem/UI muito novas | Ferramenta/ecossistema de apps consolidados | Toolkit declarativo amplo |
| Trocar Anvil/WebView | Reescrever interface/adaptadores | Reescrever para Rust/GPUI | Reescrever para Blood/UI | Preserva web frontend | Reescrever UI em DSL |

A primeira comparação pareada v0.33 está em [TAURI-COMPARISON.md](TAURI-COMPARISON.md): lista virtual de 10.000 registros, 16,234 vs 78,289 MiB de RAM privada residente, tempos ready 159 vs 501 ms. Isso é evidência local restrita, não paridade funcional do Anvil. O menor executável não garante menor RAM ou menos bugs. GPUI e Blood UI têm escopos maiores do que KovaUI; Tauri mantém a produtividade da UI web e diversidade de componentes. A vantagem hipotética de KovaUI é controle da renderização, do ciclo de vida e das alocações, particularmente em UI estática e canvas. **Até existir o mesmo protótipo, nenhuma conclusão de que KovaUI é mais rápido, mais leve ou mais seguro que os concorrentes.**

## 6. Benchmark honesto (mesmo AstroPC26)

Ideia: produzir o mesmo app mínimo em KovaUI, Rust/GPUI, Blood/UI, Tauri e, se útil, Slint. Mesmos dados e recursos, versão pinada, mesmas fontes/resolução/DPI/tema/viewport, mesmo estado de janela. Não comparar um exemplo vazio de KovaUI com o Anvil completo.

| Cenário | Métricas |
|---|---|
| Janela vazia e 5 min idle | Tempo de primeira pintura, RAM residente privada / total, commit privado, CPU total, GPU e VRAM dedicada/compartilhada, número de processos. |
| 10k e 100k cards | Frames submetidos, p50/p95/p99 de latência, CPU/GPU, VRAM, hits, recursos alocados, scroll/pan/zoom comparáveis. |
| Documento 1 MiB | Tempo de abertura, digitação, busca, replace all, undo/redo, save/reload; hash dos dados; memória e CPU. |
| Janela minimize/restore/resize e múltiplas | Tempo de retomada, perdas de target, liberação de recursos, estabilidade, operação por teclado/UIA. |
| Workspace representativo Anvil | Tarefas reais de tabs empilhadas, editor, cards e navegação; consumo, tempo de execução, taxa de sucesso e equivalência funcional. |

Rodar 5–10 repetições em ordem alternada, sem outros apps pesados e com mesmo perfil de energia. Reportar mediana e percentis mais extremos, intervalos, falhas e condições. Medir RAM por working set privado e commit separadamente; somar processos WebView no caso Tauri. Usar telemetria do Windows/Argus read-only. Não confundir submissão de frames com FPS apresentados, nem velocidade de compilação da linguagem com velocidade da GUI. Descrever se GPU está ociosa ou compartilhada com jogos.

### Referências internas medidas (não são comparação entre frameworks)

- v0.6, canvas 10k: CPU idle 0,00% na amostra; pan normal 1,11% e denso 3,01%; RAM residente privada 16,92 / 17,05 / 17,53 MiB. GPU densa 8,21%, VRAM dedicada 22,8 MiB; mediana interna 1,24ms.
- v0.7, mesmo cenário denso: CPU 2,23% (26,1% menos), mediana 0,98ms; índice de 100k consultas 149x contra referência linear.
- v0.9, commit inicial 66,20 → 36,99 MiB (44,1% menos) com mimalloc lazy; RAM residente 40,74 → 41,79 MiB, portanto não foi redução de RAM física.
- v0.19, 1 MiB de formatação global: 384 KiB de payload, referência hipotética 4 MiB de snapshots; 10,67x menor. Aplicar mediana 5,798ms; undo 5,251ms; redo 3,481ms.
- v0.20, copy 1 MiB mediana 9,706ms; decode 35,469ms; cut 64 KiB 0,493ms; paste 2,949ms. v0.21 já permite full cut/paste comprimível.
- v0.21, dois registros de cut/paste de 1 MiB: 66.564 bytes de payload (aprox. 65 KiB), contra referência teórica de 4 MiB de snapshots. GUI 48/46ms (inclui polling); uma amostra, não comparar diretamente com os tempos de modelo anteriores.
- v0.23/0.24, primeiras ações GUI de busca/replace: 43ms/42ms incluindo polling. Evidência completa e arquivos brutos nos relatórios por versão.
- v0.25, 1 MiB e 256 ocorrências: busca sem resultado 5,526ms, busca reversa com wrap 5,524ms, replace all 22,919ms, undo 1,866ms, redo 1,723ms (medianas de três execuções); 66 KiB de payload vs referência hipotética 4 MiB (~62,1x menor). [Perfil e QA atual](VALIDATION-0.25.0.md).

## 7. Dicas de engenharia e confiabilidade

1. **Evite criar por criar.** Critérios de desempenho por recurso: idle sem timer permanente, limitar cache, alocar por demanda, destruir recursos de GPU ao minimizar/fechar, evitar cópia de todos os blocos.
2. **Estabilize interfaces e dados.** Kova mantém estado e regras; C só interage com o SO. Fixe ABI, tamanhos, limites e propriedade de buffers; checar retornos HRESULT; usar APIs por janela e no thread dono.
3. **Teste invariantes:** sem truncamento silencioso, no-op sem limpar redo, falhas de save/clipboard sem apagar texto, UIA ranges revogados por revisão, Unicode completo, bloco/dado inválido rejeitado, undo/redo byte a byte. Se houver dúvida, adicione referência independente e testes gerados.
4. **Mitigue bugs do compilador.** Use a Kova pinada; rode testes release/debug e comparação de golden outputs; fuzz com seeds registradas, cobertura do C via ASan/UBSan onde suportado. Teste Windows x64 e ARM64 somente em dispositivo/CI real; não confunda ausência de issues com ausência de bugs.
5. **Comparação de confiabilidade:** medir falhas por 1.000 operações, crashes por sessão de soak, número de bugs de perda de dados/renderer/UIA com classificação, cobertura e tempo de correção, não contar estrelas ou issues totais isoladamente.
6. **Acessibilidade favorece Skydive:** nomear controles, atalhos, feedback visual, clique idempotente onde apropriado, menus de tabs persistentes e navegação previsível. Testar teclado e UIA separados de visão/agente. Não alegar compatibilidade oficial sem especificação e teste.
7. **Antes de substituir WebView:** separar arquitetura e API do Anvil, inventário de requisitos (tab stacks, cards, edição, formatos, plugins, localizações, import/export, atualizador, acessibilidade); protótipo paralelo com fixture sintética; gates de perda zero e rollback, sem migração automática.
8. **Licenças e transparência:** MIT para KovaUI, avisos de runtime/terceiros, nenhuma toolchain ou assinatura privada no repo, hashes e build reproduzível. Não incorporar código de GPUI/Blood sem avaliar licença. Publicação por autorização e revisão.
9. **Meta de qualidade 1.0:** zero defeitos críticos de perda de dados conhecidos, testes determinísticos + UI reais, estabilidade longa, limite de recursos, docs completas, métricas honestas e plataforma suportada declarada. Quem usar precisa de caminho de upgrade/recovery.

## 8. Próxima recomendação

Prioridade 1: semântica UIA de documento/Canvas e revisão de seleção rica (incluindo Narrator/IME/clipboard isolados); reduzir clipping e consolidar layout/docking responsivo, preservando defaults legados. Prioridade 2: tests de cancelamento/capture/snap em múltiplas janelas, DPI, recovery e soak, evidência de falhas por operação. Prioridade 3: benchmark ativo pareado 100/1000/4096 cards, validação de câmera/entrada e frame presentation; repetir pressões comparáveis. O comparativo PKMS2 0.0.30 de 11 abas já valida um fluxo específico, não paridade 1:1 nem substitui benchmark do toolkit. Manter versão de produção Tauri, rollback e gates de dados até cobertura representativa.

KUI-29: ActionIdSequence local, reuse in dynamic scratchpad/search row actions; keep allocator per owner, validate real UIA client when interaction parity is being tested.

KUI-30: RasterClipboard local-first, bounded WIC PNG crop/encode with alpha and explicit Windows export. Next: consume actual cropped media in host using local transport; system export only after explicit opt-in and independently isolated QA. No PNG-only consumer support assumption. [Contract](RASTER-CLIPBOARD.md).

KUI-31: composição por parágrafo com tamanho/inset reais e UIA geometric x/action identity. Legacy permanece; validar consumo em notas mistas e cliente UIA externo em replay consentido. Sem nova alegação de benchmark. [Contrato](STYLED-PARAGRAPHS.md).

KUI-32: bounded metadata-only raster dimensions WIC GetSize, consumed by PKMS local crop copy/paste without a renderer slot or full-size reencode. Next: external raster interoperability only with explicit opt-in and isolated test; no system read or DIB now. [Contract](RASTER-CLIPBOARD.md).

KUI-33: bounded WIC actual aspect-fit thumbnails (max 256, first frame, no upscale) for native media galleries. PKMS current-Space proof adopted 160px thumbnails with page-scoped release and original asset validation; expand gallery indexing and benchmark matched visual interaction later. [Contract](RASTER-CLIPBOARD.md).

KUI-35: actual Slider/RangeValue reusable native property and typed one-shot event, local keyboard/drag/cancel and stale owner/session/revision guards. Adopt in real graph range options (PKMS ac1c56b); use scaled integer audio/zoom only when source interaction is a genuine range. Next: isolated external UIA client, multi-DPI/keyboard and screen-reader review; no new performance claim. [Contract](RANGE-SLIDER.md).
