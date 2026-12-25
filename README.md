# Toppler pour Sailfish OS (Jolla)

Portage de [Tower Toppler / Nebulus](https://gitlab.com/roever/toppler) 1.3
(d'une version SDL2, GPLv2+, Andreas Röver) pour Sailfish OS. Build
personnel, même approche que `xrick-sailfish` : SDK + RPM + `deploy.sh`.

## Contrôles

- **Tactile** : **boutons visuels dessinés par-dessus le jeu** — une croix
  directionnelle en bas à gauche (appui = pression maintenue tant que le
  doigt reste posé), un bouton FIRE en bas à droite, un bouton PAUSE en
  haut à droite. Multitouch (un doigt par bouton), via les événements
  `SDL_FINGER*` de SDL ; le clic souris fait aussi office de doigt.
  On peut glisser entre les flèches sans lever le pouce. FIRE et PAUSE
  restent actifs jusqu’au relâchement, même si le doigt glisse.
  Le jeu se joue en paysage. Si Sailfish fournit une fenêtre portrait,
  tourner le téléphone vers la gauche (haut du téléphone à gauche).
  Dans les menus : les flèches naviguent, FIRE valide (Envoyée = Return,
  reconnu partout où le jeu attend « fire »). Saisie de nom (highscore) :
  le tap valide, mais il n'y a pas de clavier virtuel — le nom par défaut
  (celui de `LOGNAME`) est conservé si on ne tape rien.
- **Manette de jeu / USB / Bluetooth** : axe 0/1 ou croix directionnelle
  pour bouger, bouton 0 = tir (support SDL_Joystick d'origine).
- **Clavier** (quand même) : flèches, Espace/Entrée = tir, P = pause,
  Échap = abandon.
- Quitter : geste système Sailfish (fermer l'application).

## Partages par rapport à l'original

1. `Makefile` : dépendance `SDL2_mixer` supprimée, `-Isrc` ajouté.
2. `src/SDL_mixer.h` et `src/mixershim.cc` utilisent SDL2 pour mixer
   les bruitages et la musique originale en boucle. Le volume musical
   passe à 25 % en partie et revient à 100 % dans les menus.
   Le RPM embarque `toppler/toppler.wav`. Pour le régénérer depuis
   `toppler/toppler.ogg`, lancer `python3 prepare-music.py` sur l’hôte
   avec `libsndfile.so.1` installé avant de compiler le RPM.
3. `src/keyb.cc` : commandes tactiles (voir ci-dessus).
4. `src/screen.cc` : rotation du jeu et des boutons en plein écran.
   La vue de la tour est agrandie de 50 % avant affichage des compteurs.
   Le cadrage reste centré horizontalement. Le personnage descend de 12,5 %
   de la hauteur de l’écran pour montrer davantage de plateformes en haut.
5. `src/configuration.cc` : `fullscreen = true` par défaut (portable).
6. Emplacements d'origine conservés : données dans
   `/usr/share/toppler/toppler.dat`, scores dans `~/.toppler/` (le
   `/var/toppler` global n'est pas accessible, le jeu retombe tout seul
   sur le score local), traductions dans `/usr/share/toppler/locale`
   (8 langues, compilées sur l'hôte avec msgfmt — le buildroot du SDK
   n'a pas msgfmt, et le rpmbuild du SDK refuse de packager des globs
   sous `/usr/share/locale`).

Le fichier de données `toppler.dat` est celui fourni dans le dépôt
(précompilé) ; les règles Makefile qui nécessitent POV-Ray/GIMP ne sont
pas exécutées, on ne compile que la cible `toppler`.

## Build et installation

État : build RPM aarch64 vérifié (`RPMS/toppler-1.3-1.aarch64.rpm`,
SDK SailfishOS-5.1.0.11, cible aarch64). Attention : le fichier spec
doit se terminer par une newline (rpmbuild ignore la dernière entrée
`%files` sinon).

```sh
./deploy.sh        # IP du téléphone dans .phone (ou PHONE=...)
```

ou manuellement :

```sh
sfdk config --global target=SailfishOS-5.1.0.11-aarch64
sfdk build         # RPM dans RPMS/
scp RPMS/*.aarch64.rpm root@<phone>:/root/
ssh root@<phone> "pkcon -y install-local /root/*.aarch64.rpm"
```

Icônes : générées (PIL) dans `icons/{86,108,128,172}x…/toppler.png`
   à partir de l'icône standard du jeu (`toppler/dist/toppler40.xpm`),
   régénérables avec `python3 make-icons.py` sur l'hôte.

## Limitations

- Le sandboxing Sailjail est désactivé (comme xrick) : le jeu écrit son
  highscore dans `$HOME/.toppler` et a besoin d'un accès écran complet.
- Testé pour `aarch64` (Jolla ? / Xperia 10) ; cible `armv7hl` dispo si
  besoin de changer `.sfdk/target`.