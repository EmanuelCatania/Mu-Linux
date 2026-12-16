FROM ubuntu:22.04

# apt-get update se reintenta: los espejos de Ubuntu a veces sirven los índices
# a mitad de sincronizar ("Mirror sync in progress?") y el build fallaba.
RUN for i in 1 2 3 4 5; do apt-get update && break; [ "$i" = 5 ] && exit 1; rm -rf /var/lib/apt/lists/*; sleep 30; done \
    && apt-get install -y -o Acquire::Retries=5 --no-install-recommends \
        bash \
        ca-certificates \
        libmysqlclient21 \
    && rm -rf /var/lib/apt/lists/* \
    && useradd --create-home --home-dir /home/container --uid 988 --shell /bin/bash container

COPY pterodactyl/server/entrypoint.sh /entrypoint.sh
RUN chmod +x /entrypoint.sh

USER container
WORKDIR /home/container
ENTRYPOINT ["/entrypoint.sh"]
