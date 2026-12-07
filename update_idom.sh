#!/bin/bash
# update_idom.sh – pobiera najnowszą binarke iDom z GitHub Releases

REPO="cyniu88/malina"
INSTALL_DIR="/home/pi"
SERVICE_NAME="idom"   # nazwa systemd service (jeśli używasz), zostaw puste jeśli nie

# ── kolory ──────────────────────────────────────────────
RED='\033[0;31m'; GREEN='\033[0;32m'; YELLOW='\033[1;33m'; NC='\033[0m'
info()    { echo -e "${GREEN}[INFO]${NC}  $1"; }
warn()    { echo -e "${YELLOW}[WARN]${NC}  $1"; }
error()   { echo -e "${RED}[ERROR]${NC} $1" >&2; exit 1; }

# ── pobierz info o najnowszym release ───────────────────
info "Sprawdzam najnowszą wersję na GitHub..."

RELEASE_JSON=$(curl -sf "https://api.github.com/repos/${REPO}/releases/latest") \
  || error "Nie mogę połączyć się z GitHub API. Sprawdź internet."

VERSION=$(echo "$RELEASE_JSON" | grep '"tag_name"' | head -1 | cut -d '"' -f 4)
DOWNLOAD_URL=$(echo "$RELEASE_JSON" | grep '"browser_download_url"' | grep 'arm64' | head -1 | cut -d '"' -f 4)
BINARY_NAME=$(basename "$DOWNLOAD_URL")

[[ -z "$VERSION" ]]      && error "Nie znaleziono tagu wersji w odpowiedzi GitHub."
[[ -z "$DOWNLOAD_URL" ]] && error "Nie znaleziono URL do pobrania."

info "Najnowsza wersja: ${VERSION}"
info "Plik:            ${BINARY_NAME}"

# ── sprawdź czy już mamy tę wersję ──────────────────────
CURRENT_LINK="${INSTALL_DIR}/iDom_server"
if [[ -L "$CURRENT_LINK" ]]; then
    CURRENT=$(readlink "$CURRENT_LINK" | xargs basename)
    if [[ "$CURRENT" == "$BINARY_NAME" ]]; then
        info "Już masz najnowszą wersję (${VERSION}). Nic do roboty."
        exit 0
    else
        warn "Aktualna wersja: ${CURRENT}"
        warn "Nowa wersja:     ${BINARY_NAME}"
    fi
fi

# ── pobierz ─────────────────────────────────────────────
DEST="${INSTALL_DIR}/${BINARY_NAME}"
info "Pobieram..."
curl -L --progress-bar "$DOWNLOAD_URL" -o "$DEST" \
  || error "Pobieranie nie powiodło się."

chmod +x "$DEST"
info "Pobrano: ${DEST}"

# ── zatrzymaj serwis (jeśli skonfigurowany) ─────────────
if [[ -n "$SERVICE_NAME" ]] && systemctl is-active --quiet "$SERVICE_NAME" 2>/dev/null; then
    info "Zatrzymuję serwis ${SERVICE_NAME}..."
    sudo systemctl stop "$SERVICE_NAME"
fi

# ── podmień symlink ──────────────────────────────────────
ln -sf "$DEST" "$CURRENT_LINK"
info "Symlink: ${CURRENT_LINK} → ${DEST}"

# ── uruchom serwis (jeśli skonfigurowany) ───────────────
if [[ -n "$SERVICE_NAME" ]] && systemctl list-unit-files "${SERVICE_NAME}.service" &>/dev/null; then
    info "Uruchamiam serwis ${SERVICE_NAME}..."
    sudo systemctl start "$SERVICE_NAME"
    sleep 1
    systemctl is-active --quiet "$SERVICE_NAME" \
      && info "Serwis działa." \
      || warn "Serwis nie wystartował – sprawdź: journalctl -u ${SERVICE_NAME} -n 20"
fi

echo ""
info "Gotowe! Wersja ${VERSION} zainstalowana."
info "Uruchom ręcznie: ${CURRENT_LINK}"
