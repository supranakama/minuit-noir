# Minuit Noir : guide pour Claude

Chaîne TikTok `minuitapres`, en français : 3 histoires d'horreur illustrées par jour, inspirées de faits réels. La personne ne code pas : lui parler simplement, en français, sans jargon.

## Comment ça marche
- `.github/workflows/robot.yml` tourne chaque jour vers 14 h 17 (Paris) et prépare les 3 vidéos **du lendemain** (12:30, 18:30, 21:30, heure de Paris), puis les programme dans Buffer. `etat.json` note ce qui est déjà fait : ne pas le modifier à la main sans raison.
- Histoires : `histoires/src/eNNN-nom.txt` (format compact, à écrire), converties par `python3 outils/convertir.py histoires/src/eNNN-*.txt` en `histoires/eNNN-nom.json`. Vérifier avec `python3 -m robot verifier` (numpy, scipy et opencv requis).
- Après chaque vidéo, la branche `rendu-eNNN` contient `planche-images.jpg` (toutes les images, numérotées), `planche-video.jpg` (la vidéo finie, une vue toutes les 2 s), chaque image `NN.jpg` / `NNb.jpg`, et `info.json` (heure prévue `quand`, numéro du `post` Buffer).
- Netteté : chaque dessin (576x1024) est agrandi par IA (`NN_hd.jpg`, Real-ESRGAN, environ 3 min par image) ; si ça échoue, le dessin d'origine est utilisé. `vue-1.jpg` à `vue-3.jpg` montrent la vidéo finie en taille réelle. Vidéo limitée à environ 88 Mo (Buffer refuse plus de 100 Mo).
- Images et voix déjà dans `rendu-eNNN` sont réutilisées si la consigne et le texte n'ont pas changé.

## Commandes (gh)
- Préparer demain si le robot n'a pas tourné : `gh workflow run robot.yml -R supranakama/minuit-noir --ref main -f mode=programmer`
- Fabriquer sans publier (jusqu'à 3) : `… -f mode=test -f histoire="e012 e013 e014"` (environ 1 h)
- Refaire des images et remplacer la vidéo dans Buffer : corriger d'abord la consigne de l'image dans le `.txt`, convertir, envoyer sur main, puis `… -f mode=reparer -f histoire=e006 -f plans="08 19b"` (6 min par image, 10 images maximum). Ne marche que si la vidéo n'est pas encore publiée.
- Les vidéos elles-mêmes ne sont pas téléchargeables depuis l'espace de travail de Claude : regarder les planches.

## Contrôle des images
À refaire : tête ou membre qui flotte, corps ou main déformés, texte, signature ou logo visibles, image qui contredit la phrase, apparition invisible ou ridicule, révélation ratée (image `NNb` du plan « choc »), dernière image trop discrète. Un visage effrayant doit être un mort, un spectre ou une créature pâle : ne jamais décrire un monstre par une peau noire ou foncée (l'image devient raciste) ; écrire « pale », « chalk white », « skull-like ». Pas de gore, rien de sexualisé, enfants toujours habillés et jamais blessés à l'image. Ne pas chercher la perfection : ne refaire que ce qui se remarque.

## Écrire une histoire
Modèles à suivre : `e001` et `e002` (validés par la personne, « bien stressante, garde ce style »).
- **Faits** : partir d'une affaire réelle documentée, lue sur au moins une source sérieuse (WebSearch puis WebFetch), citée dans `source:`. Dates, lieux et faits principaux exacts. La mise en scène de la peur peut être inventée (la vidéo affiche « Inspiré de faits réels »), mais pour des personnes vivantes identifiables, écrire « imagine » ou « ils racontent », et n'accuser personne qui n'a pas été condamné. Dire honnêtement quand c'est contesté. Pas de victime récente nommée, pas de suicide, pas d'enfant tué montré.
- **Récit** : 25 à 28 plans, 270 à 310 mots. UNE histoire, UN lieu, UNE menace, dans l'ordre. Première phrase = une situation impossible qui pose une question. Lieu et date vers le 4e plan. Une seule chose étrange à la fois, de plus en plus proche.
- **Langue** : comme on parle à un ami le soir (« Et là », « Sauf que », « Alors »). Phrases liées, jamais hachées. Présent.
- **Montée** : vers les deux tiers, 3 ou 4 plans très serrés, puis le plan « choc » : `vite tremble # silence choc # image presque noire # Extreme close-up … @ mot @ neuf`, avec `<whispers>` et le mot exact où le visage surgit.
- **Fin** : retour au réel, puis dernière phrase en `<whispers> Et toi...` avec une question sur la maison du spectateur, et une apparition dans une pièce moderne (`Keep exactly the same … @ dernier mot`).
- `accroche:` 22 caractères environ, en capitales. `titre:` une phrase intrigante. `legende:` titre + émoji, puis `\n`, puis la question.
- Consignes d'image en anglais, concrètes, un seul sujet, un personnage décrit dans `p.nom:` (âge, cheveux, vêtement de couleur nette, pour qu'il reste le même). Pas de personnage, film ou marque existants. Toujours nuit ou pénombre.
- Mouvements : avance recule gauche droite haut bas fixe vite. Effets : neon lampe brume tremble coeur souffle video gyro eclair sombre. Sons : coup coup_sourd coeur vibre verrou pas goutte souffle glisse grince sirene toc cri pluie silence choc.
- Format d'une ligne : `phrase # mouvement effets # sons # image # variante @ mot @ neuf # nom`. Ne pas utiliser `#` ni `@` ailleurs.
- Numéro : suivre le dernier `eNNN`. Vérifier que le sujet n'est pas déjà traité (`histoires/`, `affaires/` contient d'anciens faits vérifiés réutilisables, `sujets.txt` des idées).

## Limites
- Ne jamais toucher à une vidéo déjà publiée, ni aux réglages du compte, ni aux secrets. Ne jamais demander de clé ou de mot de passe.
- Buffer gratuit : 10 publications programmées au maximum.
