#!/usr/bin/env bash
# smoke.sh — Build, launch, and smoke-test the Linux HTTP File Server.
#
# Usage:
#   cd /path/to/project/root
#   bash .claude/skills/run-http-file-server/smoke.sh
#
# Returns 0 if all tests pass, 1 otherwise. The server is stopped on exit.

set -euo pipefail

PROJECT_ROOT="$(cd "$(dirname "$0")/../../.." && pwd)"
SERVER_BIN="$PROJECT_ROOT/server.out"
SERVER_CONF="$PROJECT_ROOT/server.conf"
SERVER_LOG=$(mktemp /tmp/http-file-server.XXXXXX.log)
PORT=${TEST_PORT:-8080}
BASE_URL="http://localhost:$PORT"

PASS=0
FAIL=0
CURL_OPTS="--connect-timeout 3 --max-time 5"

cleanup() {
    echo ""
    echo "=== Cleaning up ==="
    pkill -f "$SERVER_BIN" 2>/dev/null || true
    rm -f "$SERVER_LOG"
}
trap cleanup EXIT

# ---- Helpers ----
pass()   { echo "  PASS: $*"; PASS=$((PASS + 1)); }
fail()   { echo "  FAIL: $*"; FAIL=$((FAIL + 1)); }
assert_status() {
    local expected="$1" url="$2" desc="$3" method="${4:-GET}"
    local actual
    if [ "$method" = "POST" ]; then
        actual=$(curl $CURL_OPTS -s -o /dev/null -w "%{http_code}" -X POST "$url" 2>/dev/null || echo "000")
    else
        actual=$(curl $CURL_OPTS -s -o /dev/null -w "%{http_code}" "$url" 2>/dev/null || echo "000")
    fi
    if [ "$actual" = "$expected" ]; then
        pass "$desc (got $actual)"
    else
        fail "$desc (expected $expected, got $actual)"
    fi
}
assert_body_contains() {
    local needle="$1" url="$2" desc="$3"
    if curl $CURL_OPTS -s "$url" 2>/dev/null | grep -Fq "$needle"; then
        pass "$desc"
    else
        fail "$desc (expected body to contain '$needle')"
    fi
}

# ---- Phase 1: Build ----
echo "=== Phase 1: Build ==="
cd "$PROJECT_ROOT"
make clean 2>/dev/null || true
make 2>&1
if [ -x "$SERVER_BIN" ]; then
    pass "Build succeeded -> $SERVER_BIN"
else
    fail "Build did not produce $SERVER_BIN"
    exit 1
fi

# ---- Phase 2: Launch ----
echo ""
echo "=== Phase 2: Launch ==="
$SERVER_BIN &> "$SERVER_LOG" &
SERVER_PID=$!
echo "  Server PID: $SERVER_PID"
echo "  Log: $SERVER_LOG"
echo "  Port: $PORT"

# Wait for readiness (up to 30 seconds)
for i in $(seq 1 60); do
    if curl --connect-timeout 1 -sf "$BASE_URL/" > /dev/null 2>&1; then
        pass "Server is ready (after ${i}x0.5s)"
        break
    fi
    sleep 0.5
done
if ! kill -0 "$SERVER_PID" 2>/dev/null; then
    fail "Server crashed during startup"
    cat "$SERVER_LOG" 2>/dev/null
    exit 1
fi

# ---- Phase 3: Tests ----
echo ""
echo "=== Phase 3: Smoke tests ==="

# 3.1 Directory listing
assert_status 200 "$BASE_URL/" "GET / (directory listing)"
assert_body_contains "Index of" "$BASE_URL/" "Directory listing contains 'Index of'"

# 3.2 Static file (txt)
STATIC_URL="$BASE_URL/push%E5%88%B0Gerrit%E5%91%BD%E4%BB%A4.txt"
assert_status 200 "$STATIC_URL" "GET static .txt file (URL-encoded Chinese)"
assert_body_contains "git push" "$STATIC_URL" "Static file body contains expected content"

# 3.3 Content-Type headers
CONTENT_TYPE=$(curl $CURL_OPTS -s -D - "$STATIC_URL" -o /dev/null 2>/dev/null | grep -i "^Content-Type:" | tr -d '\r')
if echo "$CONTENT_TYPE" | grep -qi "text/plain"; then
    pass "Content-Type for .txt is text/plain"
else
    fail "Content-Type for .txt is not text/plain: $CONTENT_TYPE"
fi

# 3.4 non-existent file
assert_status 404 "$BASE_URL/nonexistent.html" "GET non-existent file"

# 3.5 Range request
RANGE_CODE=$(curl $CURL_OPTS -s -o /dev/null -w "%{http_code}" -H "Range: bytes=0-4" "$STATIC_URL" 2>/dev/null)
if [ "$RANGE_CODE" = "206" ]; then
    pass "Range request returns 206 Partial Content"
else
    fail "Range request expected 206, got $RANGE_CODE"
fi

RANGE_BODY=$(curl $CURL_OPTS -s -H "Range: bytes=0-4" "$STATIC_URL" 2>/dev/null)
if [ "${#RANGE_BODY}" -eq 5 ]; then
    pass "Range body length is exactly 5 bytes"
else
    fail "Range body length expected 5, got ${#RANGE_BODY}"
fi

# 3.6 PNG image
PNG_URL="$BASE_URL/%E5%B1%8F%E5%B9%95%E6%88%AA%E5%9B%BE%202026-03-25%20164043.png"
assert_status 200 "$PNG_URL" "GET .png image file"

PNG_TYPE=$(curl $CURL_OPTS -s -D - "$PNG_URL" -o /dev/null 2>/dev/null | grep -i "^Content-Type:" | tr -d '\r')
if echo "$PNG_TYPE" | grep -qi "image/png"; then
    pass "Content-Type for .png is image/png"
else
    fail "Content-Type for .png is not image/png: $PNG_TYPE"
fi

# 3.7 POST — non-GET method, router returns 405
assert_status 405 "$BASE_URL/" "POST / returns 405 Method Not Allowed" POST

# ---- Phase 4: Summary ----
echo ""
echo "=== Results: $PASS passed, $FAIL failed ==="
if [ "$FAIL" -gt 0 ]; then
    echo "Server log:"
    cat "$SERVER_LOG" 2>/dev/null
    exit 1
fi
exit 0
