# KovaUI × Tauri: primeira comparação pareada (Windows x64)

30/12/2026, AstroPC26. **Duas fixtures equivalentes e independentes, não Anvil Space.** KovaUI 0.33.0 (Kova 0.3.3, Direct2D), Tauri 2.12.7 (Rust 1.97.1, Wry 0.57.3, WebView2 159.0.4402.78 detectado em perfil da fixture). Ambos release; Ryzen 7 5700X, 16 lógicos, Radeon RX 9060 XT, 16 GiB, Windows 11 x64, 144 DPI. Cliente físico 900 × 600 pixels; 600 × 400 DIP. Perfil WebView2 novo e separado por execução. Três pares alternados por cenário (12 processos host lançados). Janela vazia e lista de 10.000 linhas sintéticas (12 visíveis), texto e geometria correspondentes. Todos PIDs observados estáveis durante a amostra. Descendentes WebView2 identificados via perfil único e parentesco, deduplicados por PID.

## Medianas de três execuções

| Métrica | KovaUI vazio | Tauri vazio | KovaUI 10k | Tauri 10k |
|---|---:|---:|---:|---:|
| Tempo até título ready (ms) | 160 | 516 | 159 | 501 |
| Processos atribuídos ao app | 1 | 7 | 1 | 7 |
| RAM residente privada (MiB) | 13,820 | 74,438 | 16,234 | 78,289 |
| Working set total somado (MiB) | 37,207 | 323,133 | 42,047 | 331,426 |
| Commit privado somado (MiB) | 59,277 | 130,812 | 65,215 | 136,551 |
| CPU total normalizada, ~4 s (%) | 0,000 | 0,109 | 0,000 | 0,153 |
| GPU memória dedicada (MiB) | 14,637 | 22,637 | 17,887 | 24,137 |
| GPU memória compartilhada (MiB) | 1,844 | 5,723 | 2,848 | 3,723 |
| Soma contadores de motores GPU idle | 0 | 0 | 0 | 0 |

**No cenário 10k:** KovaUI consumiu 79,3% menos RAM privada residente (4,82x menor), 52,2% menos commit privado, 25,9% menos VRAM dedicada medida, e reportou a primeira janela pronta 3,15x mais cedo. Vazio: aproximadamente 81,4% menos RAM privada residente. Executáveis host: KovaUI 272.896 bytes (~266,5 KiB), Tauri 8.590.848 bytes (~8,19 MiB); não inclui WebView2 do sistema e não é espaço de disco total. Fonte bruta: [raw.csv](benchmarks/0.33.0-compare/raw.csv), [summary.json](benchmarks/0.33.0-compare/summary.json).

## Interpretação correta

- RAM privada residente é a principal métrica aqui; o working set total somado de diferentes PIDs pode contar páginas compartilhadas duas vezes. Commit não é quantidade de RAM física. CPU é percentual do total das 16 CPUs lógicas; 0,000 amostrado significa abaixo da resolução do intervalo, não custo zero. GPU counters retornaram uma linha de memória atribuída ao PID do motor GPU em cada cenário; pressão compartilhada e alocações de outros processos não foram atribuídas.
- A inicialização é tempo externo até título "ready" após primeira renderização reportada, não latência de primeira apresentação física. O primeiro Tauri (1.218 ms vazio) e o primeiro Kova (317 ms vazio) diferiram das execuções seguintes; perfil é novo em todas, caches do SO podem estar quentes. A mediana e dados brutos são publicados, sem esconder variabilidade.
- Ambas as interfaces virtualizaram a lista, sem loop de animação permanente. Não há cenário de scroll sob carga, edição de texto rico, canvas, plugins, múltiplas janelas nem equivalência funcional do Anvil completo nesta comparação. A diferença não justifica por si só substituir Tauri em produção. A próxima comparação deve juntar operações de editor, canvas e workflow representativo, com qualidade de interação medida separadamente.
- KovaUI continua sem dependência WebView; o projeto Rust/Tauri é separado em qa/tauri-compare apenas para estas medições. Nenhum perfil real do WebView/Anvil foi usado.

## Reproduzir

1. Build KovaUI com `build.ps1` e toolchain pinada; `dist/v0.33.0/compare.exe`.
2. Rust/Tauri fixture com MSVC + WebView2 local e dependências em cache: `$env:CARGO_TARGET_DIR = "<pasta de build descartável>"; cargo build --offline --release --manifest-path qa/tauri-compare/Cargo.toml`. O lock pinado e frontend próprios estão em qa/tauri-compare; esta build foi offline e levou 1m30s, não é um benchmark de compilação comparável.
3. `pwsh -NoProfile -File qa/compare-tauri.ps1 -KovaExe <compare.exe> -TauriExe <kovaui-tauri-compare.exe> -Pairs 3 -IdleSeconds 4`. O script cria perfis próprios numa pasta de teste, verifica 600×400 DIP/12 linhas, alterna ordem e grava CSV/JSON. Não execute com outro benchmark/carga pesada ao mesmo tempo. Não substitua o profile padrão do WebView2.

## Recomendação

A evidência valida o motivo para continuar investindo na base nativa Windows: consumo menor no cenário simples comparável. Próxima prioridade é completar fidelidade de componentes/acessibilidade/IME em um protótipo representativo e medir mesmos documentos, cards, scroll/pan e navegação do Anvil. Tauri permanece no app de produção até um piloto demonstrar equivalência, estabilidade e rollback.
