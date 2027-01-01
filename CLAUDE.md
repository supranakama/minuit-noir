# Minuit Noir : guide pour Claude

Chaîne TikTok `minuitapres`, en français : 3 histoires d'horreur illustrées par jour, inspirées de faits réels. La personne ne code pas : lui parler simplement, en français, sans jargon.

**Objectif actuel : faire grandir la communauté** (vues, visionnage jusqu'au bout, partages, commentaires, abonnés), pas la monétisation.

## Comment ça marche
- `.github/workflows/robot.yml` tourne chaque jour vers 14 h 17 (Paris) et prépare les 3 vidéos **du lendemain** (12:30, 18:30, 21:30, heure de Paris), puis les programme dans Buffer. `etat.json` note ce qui est déjà fait : ne pas le modifier à la main sans raison.
- Histoires : `histoires/src/eNNN-nom.txt` (format compact, à écrire), converties par `python3 outils/convertir.py histoires/src/eNNN-*.txt` en `histoires/eNNN-nom.json`. Vérifier avec `python3 -m robot verifier` (numpy, scipy et opencv requis).
- Après chaque vidéo, la branche `rendu-eNNN` contient `planche-images.jpg` (toutes les images, numérotées), `planche-video.jpg` (la vidéo finie, une vue toutes les 2 s), chaque image `NN.jpg` / `NNb.jpg`, et `info.json` (heure prévue `quand`, numéro du `post` Buffer).
- Netteté : chaque dessin (576x1024) est agrandi par IA (`NN_hd.jpg`, Real-ESRGAN, environ 3 min par image) ; si ça échoue, le dessin d'origine est utilisé. `vue-1.jpg` à `vue-3.jpg` montrent la vidéo finie en taille réelle. Vidéo limitée à environ 88 Mo (Buffer refuse plus de 100 Mo).
- Miniature : fabriquée automatiquement (`robot/miniature.py`) avec l'image 00 et `accroche:` (ou `miniature:` si on veut un autre texte, 3 à 6 mots), même modèle partout mais une couleur et un cadrage différents par vidéo : 7 ambiances (sang, poison, violet, braise, glace, os, marais) attribuées dans l'ordre des numéros, donc 3 couleurs différentes chaque jour. Pour en imposer une : `ambiance: violet` dans l'en-tête. La personne veut des miniatures bien différentes les unes des autres. Elle occupe les 0,4 premières secondes et Buffer la désigne à TikTok (200 ms). La contrôler : `miniature.jpg` dans `rendu-eNNN` (visage bien visible, titre lisible en petit). Pour seulement refaire le montage d'une vidéo en attente : mode `reparer` avec `plans` vide.
- Images et voix déjà dans `rendu-eNNN` sont réutilisées si la consigne et le texte n'ont pas changé.

## Commandes (gh)
- Préparer demain si le robot n'a pas tourné : `gh workflow run robot.yml -R supranakama/minuit-noir --ref main -f mode=programmer`
- Fabriquer sans publier (jusqu'à 3) : `… -f mode=test -f histoire="e012 e013 e014"` (environ 1 h)
- Refaire des images et remplacer la vidéo dans Buffer : corriger d'abord la consigne de l'image dans le `.txt`, convertir, envoyer sur main, puis `… -f mode=reparer -f histoire=e006 -f plans="08 19b"` (6 min par image, 10 images maximum). Ne marche que si la vidéo n'est pas encore publiée.
- Remplacer une publication en attente par une autre histoire : mettre son heure (`quand`) et son numéro Buffer (`post`) dans `info.json` de la branche `rendu-eNNN`, puis mode `reparer` avec `plans` vide.
- Une seule vidéo du lendemain a échoué (les autres sont programmées) : ne pas relancer `programmer` (`etat.json` la compte comme faite). Corriger la cause, lancer le mode `test` pour cette histoire, regarder sa planche, puis mettre son heure dans `quand` (heure UTC) dans `info.json` de `rendu-eNNN` en laissant `post` vide, et lancer `reparer` : le robot la programme. Vérifier d'abord dans Buffer que l'horaire est bien libre.
- Les vidéos elles-mêmes ne sont pas téléchargeables depuis l'espace de travail de Claude : regarder les planches.

## Contrôle des images
À refaire : tête ou membre qui flotte, corps ou main déformés, texte, signature ou logo visibles, image qui contredit la phrase, apparition invisible ou ridicule, révélation ratée (image `NNb` du plan « choc »), dernière image trop discrète. Un visage effrayant doit être un mort, un spectre ou une créature pâle : ne jamais décrire un monstre par une peau noire ou foncée (l'image devient raciste) ; écrire « chalk white skin », « human face of a corpse », « very wide pale eyes ». Éviter « skull-like » et « rotten » : on obtient un crâne d'Halloween, moins effrayant qu'un visage humain figé qui regarde le spectateur. Le visage doit remplir l'image au 1er plan et au choc. Pas de gore, rien de sexualisé, enfants toujours habillés et jamais blessés à l'image. Ne pas chercher la perfection : ne refaire que ce qui se remarque.

## Écrire une histoire
**Avant d'écrire, lire `analyses/APPRENTISSAGES.md`** et appliquer ses leçons et l'essai de la semaine : elles viennent des vraies statistiques et passent avant les préférences de style ci-dessous, mais jamais avant les règles sur les faits, les images, la durée (moins d'une minute) et les limites.

Modèles à suivre : `e006` à `e011` (demande de la personne du 29/12/2026 : plus flippant, plus angoissant, accroche immédiate, **moins d'une minute**, droit au but). `e001`, `e002` et `e004` sont l'ancien format long, `e003` et `e005` des modèles de format court : ne plus s'inspirer des longs pour la structure.
- **Faits** : partir d'une affaire réelle documentée, lue sur au moins une source sérieuse (WebSearch puis WebFetch), citée dans `source:`. Dates, lieux et faits principaux exacts. La mise en scène de la peur peut être inventée (la vidéo affiche « Inspiré de faits réels »), mais pour des personnes vivantes identifiables, écrire « imagine » ou « ils racontent », et n'accuser personne qui n'a pas été condamné. Dire honnêtement quand c'est contesté. Pas de victime récente nommée, pas de suicide, pas d'enfant tué montré.
- **Durée** : deux formats. Court : 10 à 13 plans, 80 à 110 mots, soit 30 à 38 secondes. Normal : 15 à 17 plans, 135 à 160 mots (refusé au-delà de 165), soit 43 à 52 secondes (le robot enlève les silences morts). La personne n'a pas encore accès à la monétisation : aucune raison de rallonger, choisir la durée qui retient le mieux selon les statistiques. Format court : garder l'accroche, 4 ou 5 faits qui montent, le choc et la question ; couper tout le reste. Le robot refuse une voix trop longue. Chaque phrase doit faire peur ou faire avancer : supprimer prénoms, contexte et détails inutiles.
- **Accroche (2 premières secondes)** : le 1er plan est déjà l'image la plus effrayante (visage ou créature face au spectateur), avec `vite tremble # frappe rale`. La 1re phrase met la menace tout près, de préférence chez le spectateur (« Il y a un homme dans ton plafond. Et il t'écoute dormir. »). Varier le sujet du 1er plan d'une histoire à l'autre, surtout dans une même journée (homme, femme, enfant de dos, créature, main qui sort du noir, silhouette derrière une vitre, œil dans une fente), car c'est aussi l'image de la miniature. Jamais de contexte, de date ni de « voici l'histoire de » avant la 2e phrase.
- **Ajouts automatiques du robot** : accroche recadrée toutes les 1,3 s environ avec un coup sourd (1re phrase courte, 8 à 14 mots, pour changer de plan avant 4 ou 5 secondes) ; bandeau « Abonne-toi » sur le dernier plan ; ligne d'abonnement dans la légende. Ne pas les écrire dans l'histoire.
- **Montée** : lieu et date en une phrase au 2e plan, puis une chose étrange par plan, toujours plus proche. Aucun plan de répit. Un seul effet `apercu` par histoire, vers le milieu (le visage du choc passe 5 images). Aux deux tiers, 2 ou 3 plans serrés qui finissent par « ... », puis le plan « choc » : `vite tremble # silence choc # image presque noire # Extreme close-up … @ mot @ neuf`, avec `<whispers>`, 5 à 8 mots, et le mot exact où le visage surgit.
- **Fin** : une vérité pire que le choc (il vivait là, on ne l'a jamais retrouvé), puis `<whispers> Et toi...` avec une question courte sur la maison du spectateur, et une dernière apparition dans une pièce moderne (`avance sombre # pas frappe # … # Keep exactly the same … @ dernier mot`). La vidéo se coupe net et repart en boucle.
- **Langue** : comme on parle à un ami le soir (« Et là », « Sauf que », « Alors »). Phrases courtes mais liées, présent.
- `accroche:` 22 caractères environ, en capitales. `titre:` une phrase intrigante. `legende:` titre + émoji, puis `\n`, puis la question.
- Consignes d'image en anglais, concrètes, un seul sujet, un personnage décrit dans `p.nom:` (âge, cheveux, vêtement de couleur nette, pour qu'il reste le même). Pas de personnage, film ou marque existants. Toujours nuit ou pénombre. Mettre une présence discrète dans les plans calmes (ombre de main, silhouette derrière une vitre).
- Mouvements : avance recule gauche droite haut bas fixe vite. Effets : neon lampe brume tremble coeur souffle video gyro eclair sombre apercu. Sons : coup coup_sourd coeur vibre verrou pas goutte souffle glisse grince sirene toc cri pluie silence choc frappe rale craque.
- Format d'une ligne : `phrase # mouvement effets # sons # image # variante @ mot @ neuf # nom`. Ne pas utiliser `#` ni `@` ailleurs.
- Numéro : suivre le dernier `eNNN`. Vérifier que le sujet n'est pas déjà traité (`histoires/`, `affaires/` contient d'anciens faits vérifiés réutilisables, `sujets.txt` des idées).

## Analyse du dimanche
- Statistiques par vidéo : Buffer `list_posts` (statut sent, `includeMetrics: true`) : vues, personnes touchées, j'aime, commentaires, partages, engagement, durée moyenne de visionnage. Rétention moyenne estimée = durée moyenne de visionnage / durée de la vidéo. Buffer ne donne ni la courbe seconde par seconde, ni le taux de fin exact, ni les abonnés : seule la personne les voit, dans TikTok Studio.
- Retrouver l'histoire d'une publication grâce au début de sa légende (`legende:` dans `histoires/src`).
- Les vidéos de moins de 48 h ont des chiffres provisoires. Avec moins de 200 vues par vidéo, une différence ne prouve rien.

## Limites
- Ne jamais toucher à une vidéo déjà publiée, ni aux réglages du compte, ni aux secrets. Ne jamais demander de clé ou de mot de passe.
- Buffer gratuit : 10 publications programmées au maximum.
