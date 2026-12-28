# Robot TikTok horreur 3D

Chaque jour, GitHub fabrique 3 vidéos d'horreur en 3D (plus d'une minute, voix, musique, bruitages, sous-titres) et les programme sur TikTok avec Buffer. Aucun abonnement, aucun ordinateur allumé.

## Installation (une seule fois)

1. **TikTok + Buffer** : crée un compte gratuit sur buffer.com et relie ta chaîne TikTok.
2. **Clé Buffer** : sur https://publish.buffer.com/settings/api, crée une clé avec les droits `account:read`, `posts:read`, `posts:write`, `assets:read`, `assets:write`. Copie-la et ne la montre à personne.
3. **GitHub** : crée un dépôt **public** (les serveurs y sont gratuits), puis envoie **tout le contenu** de ce dossier, y compris le dossier caché `.github`.
4. **Secret** : dans le dépôt, *Settings > Secrets and variables > Actions > New repository secret*. Nom : `BUFFER_API_KEY`. Valeur : ta clé.
5. **Test** : onglet *Actions > Robot horreur > Run workflow*, mode **test**. La vidéo se télécharge en bas de la page du lancement. Rien n'est publié.
6. **C'est parti** : relance avec le mode **programmer**, ou attends le lendemain : le robot démarre seul tous les jours.

Si le dossier `.github` n'apparaît pas après l'envoi : *Add file > Create new file*, nomme-le `.github/workflows/robot.yml` et colle le contenu du fichier.

Pour arrêter : *Actions > Robot horreur > ... > Disable workflow*.

## Les histoires

21 histoires sont fournies, soit 7 jours. Pour continuer :

- **Automatique et gratuit** : crée une clé sur https://aistudio.google.com (sans activer la facturation) et ajoute-la en secret `GEMINI_API_KEY`. Le robot écrit alors de nouvelles histoires quand la réserve baisse. Relis-les de temps en temps dans `histoires/`.
- **À la main** : ajoute un fichier dans `histoires/`, par exemple `022-mon-titre.txt`, sur le modèle des autres.

Chaque ligne = un plan : `décor | caméra | personnages | effets | phrase`

| Partie | Valeurs possibles |
|---|---|
| Décor | couloir hopital hotel chambre foret route cave maison bain cimetiere ascenseur telephone tele bougie photo boite |
| Caméra | avance recule travelling orbite plongee contre gros suit subjectif monstre zoomchoc fixe |
| Personnage | homme femme garcon fille vieux vieille, et les monstres ombre dame sourire blafard poupee capuche |
| Pose (`:`) | debout marche dos fuit assis couche peur bras penche approche |
| Place (`@`) | centre fond cote special (armoire, bout du couloir, reflet du miroir...) |
| Effets d'image | neon eclair choc glitch vhs rouge noir tremble pluie porte lampe apparait |
| Bruitages | toc coeur sonnerie pas souffle grince verre cri comptine grave |

## Réglages (`config.json`)

- `heures` et `fuseau` : heures de publication (12:30, 18:30, 21:30, heure de Paris).
- `voix` : `"locuteur": "jessica"` pour une voix de femme ; `lenteur` plus grand = plus lent.
- `publication` : `notification` pour recevoir un rappel et publier toi-même.
- `etiquette_ia` : signale la vidéo comme générée par IA sur TikTok. À garder activé.

## En cas de problème

Ouvre l'étape rouge dans *Actions* : le message est en français. Après correction, utilise *Re-run failed jobs*. GitHub t'envoie un mail si un lancement échoue.

## Licences

Moteur 3D, musique et bruitages : créés pour ce projet, sans extrait existant. Voix : Piper, données UPMC (CC BY-SA 4.0, créditées dans la légende). Police : Anton (SIL OFL, voir `polices/`).
