# Painel técnico KovaUI

Painel local estático do toolkit KovaUI, semelhante ao painel do projeto PKMS. Não integra runtime, não tem servidor, não acessa rede, não abre GUI durante regeneração/teste.

- Abrir index.html manualmente ou Abrir painel do projeto.cmd (na raiz).
- Atualizar status.json somente com dados confirmados; fonte version, checkpoint Unreleased, SHA da revisão validada, evidências, limitações, links relativos ao repositório.
- Executar PowerShell 5.1+ atualizar.ps1 para gerar index.html a partir do template e dados, e testar.ps1 para checar schema, links, presença das métricas e hash determinístico.
- Não misturar dados de KovaUI 0.33.0, fixture histórica, com PKMS2 0.0.30 vs referência Tauri de app. Nenhum benchmark novo de runtime é executado pelo painel. Não atualizar números só porque HEAD mudou; sourceVersion e validatedRevision são distintos da versão do último ZIP local.
