# Minuit Noir : robot de vidéos d'horreur

Chaque jour, le robot choisit les histoires suivantes du dossier `histoires/` (fichiers `e001…`), les illustre, les raconte, les monte et les envoie à Buffer, qui les publie sur TikTok.

- **Tester sans publier :** Actions > Robot horreur > Run workflow > `test`. La vidéo est en bas de la page, dans « Artifacts ».
- **Mettre en route :** même bouton, mode `programmer`, une seule fois. Ensuite, tout se fait chaque jour.
- **Arrêter :** Actions > Robot horreur > « … » > Disable workflow.
- **Heures et voix :** `config.json`.

Outils gratuits : illustrations FLUX.2 klein 4B (Apache 2.0) avec stable-diffusion.cpp, voix Gemini, écoute des mots avec faster-whisper, sons synthétisés.
Les dossiers `affaires/` et `moteur/` viennent de l'ancienne version et ne servent plus.
