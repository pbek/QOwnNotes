---
image: /img/blog/web-application-settings.webp
---

# Application Web QOwnNotes

Vous pouvez insérer des photos depuis votre téléphone mobile vers la note courante dans QOwnNotes sur l'application de bureau via l'**application Web** sur [app.qownnotes.org](https://app.qownnotes.org/).

![Navigateur de l’application Web QOwnNotes](/img/blog/web-application-browser.webp "Envoyez des photos depuis votre téléphone mobile vers QOwnNotes sur l'application de bureau")

L'application Web sur votre téléphone communique avec votre application de bureau QOwnNotes via Internet. La communication entre QOwnNotes et le service Web est **chiffrée**. Aucune image ne sera stockée sur le serveur.

La page **Application Web** des préférences permet d’activer la prise en charge de l’application web.

![Préférences de l'application Web QOwnNotes](/img/blog/web-application-settings.webp "Configurez la communication avec l'application Web")

N'oubliez pas de **copier votre jeton secret** depuis la page des préférences de QOwnNotes vers [app.qownnotes.org](https://app.qownnotes.org/) pour pouvoir communiquer avec votre instance locale de QOwnNotes. Vous pouvez également scanner le jeton à partir du code QR avec votre téléphone dans l'application Web.

Vous pouvez trouver le code source de l'application Web sur [web-app sur GitHub](https://github.com/qownnotes/web-app).

Vous pouvez également auto-héberger ce service Web, les images Docker fraîchement construites sont disponibles sur [qownnotes-web-app sur DockerHub](https://hub.docker.com/repository/docker/pbeke/qownnotes-web-app).
