# Moved to `emapupi/mu-linux-pterodactyl`

This repository keeps the **0.97** line of MU Linux. New releases, including
the 0.98 line ("0.97+99"), are published in
[`emapupi/mu-linux-pterodactyl`](https://hub.docker.com/r/emapupi/mu-linux-pterodactyl), which also has every
0.97 tag copied from here.

To switch, change the image name in your compose file or egg:

```
emapupi/mu-linux-97k-pterodactyl:<tag>  ->  emapupi/mu-linux-pterodactyl:<tag>
```

Use the line tag (`0.97` or `0.98`) instead of `latest` so an update does not
move you to another line: the 0.98 line changes the protocol, the database and
the data files. Upgrade guide at [mu-linux.com](https://mu-linux.com).
