# Relais de diffusion audio

L'ESP32 envoie un seul flux à ce relais, qui le diffuse au public avec l'état du répéteur : signal reçu (S-mètre), réception
(RX) et émission (TX). La charge du répéteur ne dépend donc pas du
nombre d'auditeurs, et son interface web n'est jamais exposée sur Internet.

```
ESP32 --(réseau local, port 8010)--> receiver --> ffmpeg (MP3 48 kbit/s) --> Icecast --> auditeurs
```

## Installation

Il faut une machine (PC, Raspberry Pi...) avec Docker, sur le même réseau que le répéteur.

1. `cp .env.example .env`, puis remplir `RELAY_TOKEN` et `SOURCE_PASSWORD` avec deux valeurs différentes, obtenues avec
   `openssl rand -hex 24`. `STREAM_NAME` est le nom affiché sur la page publique et dans le widget (« Répéteur » s'il
   est vide).
2. `docker compose up -d --build`
3. Dans l'interface du répéteur, onglet « Système », carte « Diffusion audio » : adresse de cette machine, port 8010,
   valeur de `RELAY_TOKEN`, puis activer. L'état doit passer à « connectée ».
4. Écouter sur `http://<adresse de la machine>:8000/`. La même page montre l'état du répéteur, mis à jour chaque seconde.

Les réglages restent dans l'interface du répéteur, avec un compte : la page publique ne montre que l'état et le son.

## Mise à jour

Mettre à jour le relais **avant** le répéteur : un firmware récent envoie l'état, qu'un ancien relais refuse (diffusion
« refusée »). Un relais récent accepte les anciens firmwares, sans état. `docker compose up -d --build` suffit.

## Ouverture sur Internet

- Avec un nom de domaine : remplir `DOMAIN` dans `.env`, rediriger les ports 80 et 443 de la box vers cette machine, puis
  `docker compose --profile https up -d`. Le certificat HTTPS est obtenu automatiquement.
- **Ne jamais rediriger** le port 8010 (réception, non chiffré) ni l'interface web du répéteur.
- Chaque auditeur consomme environ 50 kbit/s en débit montant ; `MAX_LISTENERS` fixe la limite.
- Vérifier les conditions réglementaires de rediffusion du trafic radioamateur avant d'ouvrir le flux au public.

## Widget pour un autre site

`widget.html` est une version compacte de la page publique : titre, voyants RX/TX, S-mètre et bouton Écouter. Elle
s'intègre dans un autre site, par exemple un bloc « HTML personnalisé » de WordPress :

```html
<iframe src="https://<DOMAIN>/widget.html?titre=Relais%20F1ZLO" title="Répéteur en direct"
        style="width:100%;max-width:400px;height:160px;border:0"></iframe>
```

- Le relais doit être en HTTPS (profil `https`) : un site en HTTPS bloque une iframe ou un son en HTTP.
- `titre` est facultatif (60 caractères au plus, espaces écrits `%20`) : sans lui, le widget affiche `STREAM_NAME`.
- Le fond de la page est transparent autour de la carte, qui occupe toute la largeur de l'iframe.

## Dépannage

`docker compose logs -f receiver` affiche les connexions du répéteur. Le flux est silencieux hors émission : c'est normal.
La page indique « Répéteur hors ligne » si le répéteur n'envoie plus rien depuis 10 s, et « Relais de diffusion
indisponible » si le relais lui-même ne répond plus.
