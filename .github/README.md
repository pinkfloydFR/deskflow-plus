# Deskflow Plus Files

**Un seul clavier et une seule souris pour plusieurs ordinateurs.** Poussez la souris au bord de l'écran : elle passe
sur l'ordinateur d'à côté, et le clavier la suit. Le copier-coller aussi, fichiers compris.

*[English summary below.](#in-english)*

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="../docs/images/accueil-sombre.png">
  <source media="(prefers-color-scheme: light)" srcset="../docs/images/accueil-clair.png">
  <img alt="La page Écrans de Deskflow Plus Files : la carte des écrans de deux ordinateurs, avec une ligne verte là où la souris passe de l'un à l'autre." src="../docs/images/accueil-clair.png">
</picture>

> [!NOTE]
> Ce dépôt est un fork de [wesleypayton/deskflow-plus](https://github.com/wesleypayton/deskflow-plus), lui-même un fork
> de [Deskflow](https://github.com/deskflow/deskflow). Il est entretenu à part : les problèmes propres à cette
> version ne sont pas à signaler chez eux.

## Télécharger

Prenez `deskflow-plus-files-X.Y.Z-win-x64-portable.zip` dans la
[dernière version](https://github.com/pinkfloydFR/deskflow-plus-files/releases/latest). Il n'y a pas d'installeur : c'est une
copie portable, à décompresser dans le dossier de votre choix, qui garde ses réglages avec elle. **Windows 64 bits
uniquement.**

Les fichiers ne sont pas signés. Au premier lancement, Windows peut afficher un avertissement : choisissez
**Informations complémentaires**, puis **Exécuter quand même**. Si Windows signale qu'il manque `VCRUNTIME140` ou
`MSVCP140`, installez [vc_redist.x64.exe](https://aka.ms/vc14/vc_redist.x64.exe).

## Premiers pas

1. Quittez Deskflow, Mouse Without Borders ou ShareMouse sur les deux ordinateurs : un seul programme doit partager la
   souris.
2. Décompressez le zip sur chaque ordinateur et lancez `deskflow.exe`. L'application démarre **près de l'horloge** :
   cliquez sur son icône pour ouvrir la fenêtre.
3. Sur l'ordinateur qui a le clavier et la souris, choisissez **Cet ordinateur partage son clavier et sa souris**.
   C'est le *serveur*.
4. Sur l'autre, choisissez **Cet ordinateur est contrôlé depuis un autre**, puis **Rechercher...** pour trouver le
   serveur. C'est le *client*.
5. Autorisez l'accès au réseau si Windows le demande, et acceptez l'empreinte de l'autre ordinateur à la première
   connexion.
6. Sur la page **Écrans** du serveur, placez les ordinateurs comme sur votre bureau. La souris passe là où il y a une
   **ligne verte**.

## Ce qu'il sait faire

**Écrans**
- Disposition libre : chaque ordinateur est dessiné avec ses vrais écrans, à placer où vous voulez.
- Si un ordinateur ne répond plus, la page d'accueil le dit et liste ce qu'il faut vérifier.

**Copier-coller et fichiers**
- Texte, images, fichiers et dossiers, dans les deux sens.
- Glisser des fichiers d'un ordinateur à l'autre avec la souris.
- Une limite de taille réglable pour le texte et les images, une autre pour les fichiers.

**Souris et clavier**
- La souris d'un client peut elle aussi passer sur les autres ordinateurs.
- Contrôle des **fenêtres administrateur**, des demandes d'autorisation et de l'écran de connexion, après une seule
  activation dans **Aide et outils**.
- Raccourcis pour changer d'ordinateur ou bloquer la souris sur un écran.

**Au quotidien**
- Démarrage discret près de l'horloge, sans fenêtre qui surgit, et reconnexion automatique.
- Mises à jour : l'application les cherche, vous demande, vérifie le téléchargement et s'installe. Vos réglages sont
  gardés.
- Connexion chiffrée.
- Thème clair ou sombre, qui suit Windows ou se choisit à la main.
- Une bulle d'explication au survol des réglages, pour savoir ce que chacun change.

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="../docs/images/aide-outils-sombre.png">
  <source media="(prefers-color-scheme: light)" srcset="../docs/images/aide-outils-clair.png">
  <img alt="La page Aide et outils : version à jour, fenêtres administrateur prises en charge, export de la configuration et aide." src="../docs/images/aide-outils-clair.png">
</picture>

## Fenêtres administrateur

Windows interdit à un programme ordinaire de piloter une fenêtre administrateur : la souris y reste sans effet. Un
service Windows peut le faire. Pour l'installer, ouvrez **Aide et outils**, puis **Activer** en face de « Fenêtres
administrateur ». Windows demande une autorisation, une seule fois. À faire sur chaque ordinateur.

Si vous déplacez le dossier de l'application, refaites cette activation.

## Mises à jour

L'application cherche une nouvelle version peu après son démarrage, puis une fois par jour. Pour vérifier tout de
suite : **Aide et outils**, puis **Vérifier maintenant**. Le choix entre demander, installer sans demander ou ne jamais
chercher se fait dans **Application**.

L'installation automatique passe par le service des fenêtres administrateur. Sans lui, l'application ouvre la page de
téléchargement, et il suffit de décompresser le zip par-dessus l'ancien dossier, sans toucher à `settings`.

## En cas de problème

| Ce qui se passe | À vérifier |
|---|---|
| Les ordinateurs ne se connectent pas | Même réseau, accès autorisé dans le pare-feu Windows, chiffrement et port identiques des deux côtés |
| La souris ne passe pas à un endroit | Seules les lignes vertes laissent passer : rapprochez les écrans sur la carte |
| La souris est sans effet sur une fenêtre | C'est une fenêtre administrateur, voir plus haut |
| Une image ou un fichier n'arrive pas | Sa taille dépasse la limite de la page **Copier-coller** |
| La souris saccade | Wi-Fi faible, réseau chargé ou grosse image en cours de copie |

La page **Journal** raconte ce qui s'est passé : connexions, copies, mises à jour et problèmes, avec quoi faire.

Pour aller plus loin, passez le niveau du journal sur **Débogage** dans **Application**, onglet **Journaux**, refaites
l'essai, puis lisez son onglet **Journal technique** ou enregistrez-le. Ce fichier contient le nom et l'adresse de vos ordinateurs :
relisez-le avant de le partager.

## Limites connues

- Windows uniquement. macOS et Linux ne sont ni compilés ni testés ici.
- Les fichiers, les vrais écrans et la souris d'un client demandent Deskflow Plus Files, ou Deskflow Plus, sur les deux
  ordinateurs. Avec Deskflow, Input Leap ou Barrier en face, il reste la souris, le clavier et le presse-papiers.
- Deskflow et Deskflow Plus Files utilisent le même port : un seul à la fois.

## Désinstaller

Quittez l'application, puis supprimez son dossier. Si vous aviez activé les fenêtres administrateur, retirez d'abord le
service, dans un terminal ouvert en administrateur :

```bat
sc stop DeskflowPlus
sc delete DeskflowPlus
```

## Compiler

Comme Deskflow : voir [docs/dev/build.md](../docs/dev/build.md). Le zip portable se fabrique ensuite avec
[`deploy/windows/make-portable-zip.ps1`](../deploy/windows/make-portable-zip.ps1).

## In English

Deskflow Plus Files shares one keyboard and mouse between computers: push the cursor off the edge of a screen and it
carries on to the next computer, with the clipboard, files included. This fork of
[wesleypayton/deskflow-plus](https://github.com/wesleypayton/deskflow-plus) adds a redesigned window with a map of your
screens, light and dark themes, an explanation on hover for the settings, control of administrator windows from a
portable copy, portable copies that update themselves, and fixes to copying files between computers.

Windows only. Unzip the portable copy from the [latest release](https://github.com/pinkfloydFR/deskflow-plus-files/releases/latest)
on each computer and run `deskflow.exe`; it starts next to the clock. The app itself is available in English and nine
other languages.

## Crédits

Deskflow Plus Files repose sur [Deskflow](https://github.com/deskflow/deskflow) et ses
[contributeurs](https://github.com/deskflow/deskflow/graphs/contributors), héritier de Synergy, créé par Chris Schoeneman
en 2001. La disposition libre et le transfert de fichiers viennent de
[wesleypayton/deskflow-plus](https://github.com/wesleypayton/deskflow-plus).

Les ajouts de Deskflow Plus et de ce fork ont été écrits avec Claude, le modèle d'IA d'Anthropic, sous la direction de
leurs mainteneurs.

## Licence

[GPL-2.0](../LICENSE) avec une [exception OpenSSL](../LICENSES/LicenseRef-OpenSSL-Exception.txt), comme Deskflow.
