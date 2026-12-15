# scripts/ue live status|py|shot|dump — talk to the editor that has this project open.
SUB="$1"; shift || true
case "$SUB" in
  status|shot|dump) python3 "$LIB_DIR/live_client.py" "$SUB" "$@"; exit $? ;;
  py)               python3 "$LIB_DIR/live_client.py" exec "$@"; exit $? ;;
  *) echo "usage: scripts/ue live status|py <script.py | -c CODE>|shot [out.png]|dump"; exit 2 ;;
esac
