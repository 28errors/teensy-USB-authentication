set -u

violations=0

forbidden='Arduino\.h|Wire\.h|SPI\.h|arduino|FreeRTOS|stm32|imxrt|teensy|platform/(host|qemu|teensy)'

for f in core/*.c core/*.h; do
    [ -e "$f" ] || continue
    if grep -nE "#include.*($forbidden)" "$f" >/tmp/kl_hits 2>/dev/null; then
        while IFS= read -r hit; do
            echo "LAYERING FAIL: $f:$hit"
            violations=$((violations + 1))
        done < /tmp/kl_hits
    fi
done

for f in core/*.c; do
    [ -e "$f" ] || continue
    if grep -nE '\b(malloc|free|printf|delay|isdigit)\s*\(' "$f" >/tmp/kl_hits 2>/dev/null; then
        while IFS= read -r hit; do
            echo "LAYERING FAIL: $f:$hit  (core must stay free of libc/OS calls)"
            violations=$((violations + 1))
        done < /tmp/kl_hits
    fi
done

rm -f /tmp/kl_hits

if [ "$violations" -gt 0 ]; then
    echo
    echo "core/ must not depend on a platform. See adr/001."
    exit 1
fi

echo "layering ok: core/ is free of platform dependencies"
exit 0
