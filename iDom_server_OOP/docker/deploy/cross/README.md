# Budowanie iDom na Raspberry Pi (ARM64)

Ten builder używa 64-bitowego Debiana Bookworm uruchomionego jako kontener
ARM64. Na laptopie x86 Docker emuluje kontener przez QEMU. To ta sama metoda
co w GitHub Actions; nie jest to cross-kompilator `aarch64-linux-gnu`.

Wynikiem jest aplikacja dla 64-bitowego Raspberry Pi OS/Debiana. Na systemie
32-bitowym Raspberry Pi binarka nie zadziała.

## Wymagania

- Docker Engine albo Docker Desktop z Docker Compose v2
- repozytorium sklonowane tak, aby w jego katalogu głównym znajdował się
  katalog `iDom_server_OOP`
- obsługa emulacji ARM64 przez QEMU/binfmt

Sprawdź QEMU:

```bash
docker run --rm --platform linux/arm64 arm64v8/debian:bookworm uname -m
```

Oczekiwany wynik: `aarch64`. Jeśli pojawi się `exec format error`, zarejestruj
emulację ARM64 w backendzie Dockera:

```bash
docker run --privileged --rm tonistiigi/binfmt --install arm64
```

## Pierwsze użycie i kolejne buildy ARM64

Uruchom polecenia z katalogu głównego repozytorium (tego, który zawiera
`iDom_server_OOP`).

Najprościej uruchomić skrypt. Przy pierwszym uruchomieniu sam zbuduje obraz
buildera; później użyje go ponownie:

```bash
bash iDom_server_OOP/docker/deploy/cross/start.sh
```

Obraz zawiera zależności, więc nie są instalowane ponownie przy każdym buildzie.
Jeśli wolisz zbudować obraz osobno albo zmieniłeś `Dockerfile`, użyj:

```bash
docker compose -f iDom_server_OOP/docker/deploy/cross/docker-compose.yml \
  build arm64-builder
```

Skrypt tworzy tymczasowy kontener, kompiluje aplikację i usuwa kontener po
zakończeniu. Obraz oraz zainstalowane w nim zależności pozostają lokalnie.
Domyślnie kompilacja używa 12 zadań równolegle. Możesz zmienić tę wartość:

```bash
BUILD_JOBS=4 bash iDom_server_OOP/docker/deploy/cross/start.sh
```

Binarka będzie dostępna na hoście tutaj:

```text
iDom_server_OOP/docker/deploy/cross/build-arm64/iDom_server-CMAKE
```

Jeśli zmienisz Dockerfile i chcesz wymusić ponowne zbudowanie obrazu wraz z
warstwami zależności:

```bash
docker compose -f iDom_server_OOP/docker/deploy/cross/docker-compose.yml \
  build --no-cache arm64-builder
```

## Build natywny na laptopa

Build dla architektury laptopa wykonaj osobno, również z katalogu głównego
repozytorium:

```bash
cmake -S iDom_server_OOP -B iDom_server_OOP/build-native
cmake --build iDom_server_OOP/build-native --parallel
```

Używaj osobnych katalogów builda dla laptopa i ARM64, ponieważ CMake zapisuje
architekturę i kompilator w cache.
