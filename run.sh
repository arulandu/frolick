#!/usr/bin/env bash
set -e

# deploy_r4wifi_ghostty.sh
# Usage: ./deploy_r4wifi_ghostty.sh

# Hardcoded sketch folder
SKETCH="frolick"
BAUD="115200"
FQBN="arduino:renesas_uno:unor4wifi"
SESSION_TITLE="Arduino R4 WiFi Monitors"

# Step 1: Compile the sketch
echo "→ Compiling sketch '$SKETCH' for $FQBN"
arduino-cli compile --fqbn "$FQBN" "$SKETCH"

# Step 2: Kill any existing monitors and terminal windows to free ports
echo "→ Shutting down existing serial monitors and terminal windows…"
pkill -f "arduino-cli monitor" || true
osascript -e "tell application \"Terminal\" to quit" || true

# Step 3: Update core index & install Renesas core
echo "→ Updating core index & installing Renesas core…"
arduino-cli core update-index

# Step 4: Detect UNO R4 WiFi ports
PORTS=$(arduino-cli board list | awk '/arduino:renesas_uno:unor4wifi/ {print $1}')
if [ -z "$PORTS" ]; then
  echo "⚠️  No Renesas UNO R4 WiFi boards found." >&2
  exit 1
fi

echo "   Found ports: $PORTS"

# Step 5: Upload to each board in parallel (disable 1200bps touch)
echo "→ Uploading to each board in parallel…"
upload_pids=()
for p in $PORTS; do
  echo "   • Starting upload to $p"
  arduino-cli upload -p "$p" --fqbn "$FQBN" "$SKETCH" &
  upload_pids+=($!)
done

# Wait for all uploads to complete
echo "→ Waiting for all uploads to complete…"
for pid in "${upload_pids[@]}"; do
  wait $pid
done
echo "✅ All uploads completed!"

# Step 6: Open new terminal windows for serial monitors
echo "→ Opening new terminal windows for serial monitors…"
i=1
for p in $PORTS; do
  echo "   • Opening terminal for $p"
  osascript -e "tell application \"Terminal\" to do script \"echo '[Monitor #$i on $p]'; arduino-cli monitor -p '$p' --config $BAUD\"" -e "tell application \"Terminal\" to activate"
  i=$((i+1))
done

# Done
echo "✅ Done! Serial monitors are now running in new terminal windows."