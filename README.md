# Robot TikTok horreur 3D

Chaque jour, GitHub fabrique 3 vidéos d'horreur en 3D (plus d'une minute, voix, musique, bruitages, sous-titres) et les programme sur TikTok avec Buffer. Aucun abonnement, aucun ordinateur allumé.

## Installation (une seule fois)

1. **TikTok + Buffer** : crée un compte gratuit sur buffer.com et relie ta chaîne TikTok.
2. **Clé Buffer** : sur https://publish.buffer.com/settings/api, crée une clé avec les droits `account:read`, `posts:read`, `posts:write`, `assets:read`, `assets:write`. Copie-la et ne la montre à personne.
3. **GitHub** : crée un dépôt **public** (les serveurs y sont gratuits), puis envoie **tout le contenu** de ce dossier, y compris le dossier caché `.github`.
4. **Secret** : dans le dépôt, *Settings > Secrets and variables > Actions > New repository secret*. Nom : `BUFFER_API_KEY`. Valeur : ta clé.
5. **Test** : onglet *Actions > Robot horreur > Run workflow*, mode **voix**, puis **test**. La vidéo se télécharge en bas de la page du lancement. Rien n'est publié.
6. **C'est parti** : relance avec le mode **programmer**, une seule fois à la main. Ensuite, le robot démarre seul tous les jours.

Si le dossier `.github` n'apparaît pas après l'envoi : *Add file > Create new file*, nomme-le `.github/workflows/robot.yml` et colle le contenu du fichier.

Pour arrêter : *Actions > Robot horreur > ... > Disable workflow*.

## La voix

- **Gemini** (la plus vivante) : crée une clé gratuite sur https://aistudio.google.com/apikey, sans activer la facturation, et ajoute-la en secret `GEMINI_API_KEY`.
- **Kyutai** : utilisée automatiquement s'il n'y a pas de clé ou si le quota gratuit est atteint.

Lance le mode **voix** pour recevoir des extraits, puis écris ton choix dans `config.json` : `voix_gemini` (Algenib, Charon, Enceladus...). Le ton se règle avec `style`.

## Les histoires

24 histoires tirées de vrais dossiers dans `affaires/` (fichiers qui commencent par `d`), chacune avec sa source, soit 8 jours. Avec la clé Gemini, le robot en écrit ensuite de nouvelles à partir des articles Wikipédia listés dans `sujets.txt`. Relis-les de temps en temps : une IA peut se tromper. Tu peux aussi ajouter des sujets ou des fichiers toi-même. Le dossier `histoires/` et les fichiers d'`affaires/` sans `d` au début ne servent plus.

Les balises `<whispers>`, `<short pause>`, `<gasp>` ou `<sigh>` dans une phrase dirigent la voix Gemini.

Chaque ligne = un plan : `décor | caméra | personnages | effets | phrase`

| Partie | Valeurs possibles |
|---|---|
| Décor | couloir hopital hotel chambre clinique cuisine salon grenier cave bain eglise bureau maison foret route cimetiere ascenseur, ou un objet : telephone tele bougie photo boite croix ouija journal horloge vitrine |
| Caméra | avance recule travelling orbite plongee contre gros suit subjectif monstre zoomchoc fixe |
| Personnage | homme femme garcon fille vieux vieille policier pretre medecin infirmiere enqueteur juge, et les figures inquiétantes ombre dame sourire blafard poupee capuche demon possede possedee |
| Pose (`:`) | debout marche dos fuit assis couche peur bras penche approche levite mur croix torche prie convulse telephone |
| Place (`@`) | centre fond cote special (armoire, bout du couloir, reflet du miroir...) |
| Effets d'image | neon eclair choc glitch vhs rouge noir tremble pluie porte lampe apparait gyro vole chaise mouches visage eau terre lit siege leve |
| Bruitages | toc coeur sonnerie pas souffle grince verre cri comptine sirene priere boum |

## Réglages (`config.json`)

- `heures` et `fuseau` : heures de publication (12:30, 18:30, 21:30, heure de Paris).
- `publication` : `notification` pour recevoir un rappel et publier toi-même.
- `etiquette_ia` : signale la vidéo comme générée par IA sur TikTok. À garder activé.

## En cas de problème

Ouvre l'étape rouge dans *Actions* : le message est en français. Après correction, utilise *Re-run failed jobs*. GitHub t'envoie un mail si un lancement échoue.

## Licences

Moteur 3D, musique et bruitages : créés pour ce projet, sans extrait existant. Voix : Gemini (Google) ou Pocket TTS (Kyutai, CC BY 4.0). Police : Anton (SIL OFL, voir `polices/`).
