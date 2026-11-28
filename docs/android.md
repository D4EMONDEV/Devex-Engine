# Publier un jeu sur Android

Devex exporte un jeu pour Android en APK, à installer directement, ou en AAB, pour le Play Store. Un téléphone qui a
Vulkan 1.3 dessine avec Vulkan ; un autre, en Vulkan 1.1 ou sans Vulkan, avec OpenGL ES 3.0, comme le renderer
Compatibility. Le C++ du jeu se compile avec le NDK, et le C# tourne avec Mono. Ce guide dit ce qu'il faut, comment
exporter, essayer et publier, et ce qu'Android change. Les raisons des choix sont dans
[decisions.md](decisions.md#android-sans-vulkan-13--décidé-le-2026-11-18).

## Ce qu'il faut

- **Android Studio**, qui installe le SDK d'Android et Java : l'éditeur les trouve seul, ou les prend où
  **Editor Settings > Export** les désigne.
- **Le NDK pour un jeu dont le C++ fait quelque chose**, depuis le *SDK Manager* d'Android Studio (onglet *SDK Tools*,
  *NDK (Side by side)*). Le moteur est construit avec le r29.
- **Le SDK .NET 10 pour un jeu en C#**, comme pour l'exporter sur un ordinateur. Le premier export télécharge de NuGet le
  runtime Mono de chaque architecture choisie, environ 25 Mo chacune, une fois pour toutes.
- **Le moteur construit pour Android**, qui vient avec l'éditeur dans `platforms/android`, pour les trois architectures.
  Depuis les sources, ce sont les builds `android-arm64`, `android-arm32` et `android-x86_64` à côté de celui de l'éditeur
  (voir le [README](../README.md)).

## Exporter

1. Ouvrir **Project > Export Game...** et choisir **Android** dans la liste de gauche.
2. Remplir l'onglet **Options** :
   - **Export Path** : `export/android` par défaut, où l'APK ou l'AAB arrive.
   - **Package Name** : le nom sous lequel Android connaît le jeu, comme `com.studio.jeu`. Vide, il vient du nom du jeu.
     Il ne doit plus changer une fois le jeu publié.
   - **Version** est celle que voit le joueur ; **Version Code** grandit à chaque version envoyée au Play Store.
   - **Orientation** : paysage, portrait, ou selon le téléphone (*Sensor*).
   - Les architectures : **Phones (arm64)** pour les téléphones, **Phones, 32 Bits (armeabi-v7a)** pour ceux dont
     l'Android est en 32 bits, même avec un processeur 64 bits, et **Emulator (x86_64)** pour l'émulateur d'Android
     Studio. Chacune grossit l'APK de la taille de son moteur.
   - **Format** : *APK, to install directly*, ou *AAB, for the Play Store*.
   - **Install on Device** installe et lance l'APK sur le téléphone branché ou l'émulateur.
   - **Release Key** signe avec la clé du jeu (voir plus bas). Sans elle, une clé de débogage des outils signe le jeu, ce
     qui suffit pour l'essayer.
3. **Export Project** exporte. Les problèmes qui l'empêchent s'écrivent en rouge en bas. La première fois, Gradle
   télécharge ce qu'il lui faut, quelques minutes, et les textures sont converties en ASTC pour les téléphones ;
   l'émulateur seul garde le BC, qu'il lit.

En ligne de commande, avec les mêmes réglages que le projet garde :

```powershell
devex-editor-console --export <Jeu>.dvxproj --platform android --abi arm64-v8a --install
```

`--abi` se répète pour plusieurs architectures (`arm64-v8a`, `armeabi-v7a`, `x86_64`), `--format aab` fait un AAB,
`--release` signe avec la clé du jeu et `--output <dossier>` change le dossier.

## Essayer

- **Sur un téléphone** : activer les *Options pour les développeurs* (sept appuis sur le numéro de build), puis le
  *Débogage USB*, brancher le téléphone et accepter l'ordinateur. **Install on Device** fait le reste.
- **Sur l'émulateur** : créer un appareil x86_64 dans le *Device Manager* d'Android Studio, le démarrer, et cocher
  **Emulator (x86_64)**.
- **Le journal du jeu** : `adb logcat -s Devex`, où le moteur écrit tout ce qu'il écrit sur un ordinateur, avec le
  renderer choisi (« Drawing with OpenGL ES… » ou le GPU de Vulkan) et, pour le C#, « C# runtime started with Mono ».
- **OpenGL ES sur un téléphone qui a Vulkan**, pour voir ce que verront les autres :
  `adb shell setprop debug.devex.renderer opengl`, puis relancer le jeu ; `''` à la place d'`opengl` revient au choix
  du téléphone.

## Publier sur le Play Store

1. Créer la clé du jeu une fois, avec le `keytool` de Java (celui d'Android Studio convient) :

   ```powershell
   keytool -genkeypair -v -keystore jeu.jks -alias jeu -keyalg RSA -keysize 2048 -validity 10000
   ```

   La garder en lieu sûr : une mise à jour du jeu doit être signée par la même clé.
2. Dans les options, cocher **Release Key**, et donner **Keystore File**, **Key Alias**, **Keystore Password** et
   **Key Password**. Ils sont gardés dans le cache du projet, hors du contrôle de version, les mots de passe en clair.
3. Choisir *AAB, for the Play Store*, faire grandir **Version Code**, et exporter. L'AAB s'envoie dans la Play Console.

## Ce qu'Android change

- **Le dessin** : Vulkan 1.3 garde tout ce que dessine le renderer choisi ; OpenGL ES 3.0 dessine ce que dessine
  Compatibility. La carte **Mobile** de **Project Settings > Rendering** coupe sur Android ce qu'un téléphone dessine
  trop lentement, et **Render Scale** dessine la scène avec une part des pixels de l'écran avant de l'agrandir ;
  l'interface garde chaque pixel. **Mobile Preset** met les réglages d'un nouveau projet, dont 50 %.
- **Le toucher** : `UiTouchButton` et `UiTouchStick` posent sur l'interface des boutons et des joysticks qui déclenchent
  des actions d'entrée, comme dans l'arène du projet `samples/sandbox`. Cochés *touch screen only*, ils ne s'affichent
  que sur un écran tactile.
- **Le C#** : le même code que sur un ordinateur, composants, systèmes, coroutines et vues des composants C++. Mono le
  compile au lancement ; le premier lancement après une installation copie aussi ses assemblies dans le stockage de
  l'application. La cryptographie de .NET (`System.Security.Cryptography`, hors nombres aléatoires) n'y est pas encore.
- **La taille** : un APK pour arm64 fait environ 17 Mo avec le sandbox ; le C# y ajoute environ 3 Mo par architecture,
  la bibliothèque de .NET étant élaguée à ce que le jeu utilise.
