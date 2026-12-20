FROM node:20-alpine

LABEL org.opencontainers.image.version="0.97.57" org.opencontainers.image.source="https://github.com/EmanuelCatania/Mu-Linux"

WORKDIR /app

# bsdtar (libarchive): descomprime los zip, rar, 7z y tar que el panel sube como
# parches del launcher.
RUN apk add --no-cache libarchive-tools

COPY package.json package-lock.json* ./
RUN npm install --omit=dev

COPY server.js mu-version.js ./

ENV PORT=8090
EXPOSE 8090

CMD ["npm", "start"]
