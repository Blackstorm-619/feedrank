#!/usr/bin/env bash
# End-to-end smoke test against a running FeedRank server.
#
#   BASE_URL=http://localhost:8080 ./scripts/smoke.sh
#
# Safe to run repeatedly against the same database: every run uses fresh,
# uniquely named users and never wipes data. Requires only bash and curl.
set -uo pipefail

BASE_URL="${BASE_URL:-http://localhost:8080}"
RUN="$(date +%s)$RANDOM"
PASS=0
FAIL=0
BODY=""

green() { printf '\033[32m%s\033[0m' "$1"; }
red() { printf '\033[31m%s\033[0m' "$1"; }

# check <description> <expected-status> <METHOD> <path> [json-body]
check() {
    local desc="$1" expected="$2" method="$3" path="$4" data="${5:-}"
    local args=(-s -w '\n%{http_code}' -X "$method" "$BASE_URL$path")
    [ -n "$data" ] && args+=(-H 'Content-Type: application/json' --data-raw "$data")
    local out code
    out="$(curl "${args[@]}")"
    code="${out##*$'\n'}"
    BODY="${out%$'\n'*}"
    if [ "$code" = "$expected" ]; then
        PASS=$((PASS + 1)); printf '  %s %-52s %s\n' "$(green PASS)" "$desc" "$code"
    else
        FAIL=$((FAIL + 1)); printf '  %s %-52s expected %s, got %s\n      %s\n' "$(red FAIL)" "$desc" "$expected" "$code" "$BODY"
    fi
}

# expect <description> <substring>: asserts the last response body contains substring.
expect() {
    if [[ "$BODY" == *"$2"* ]]; then
        PASS=$((PASS + 1)); printf '  %s %s\n' "$(green PASS)" "$1"
    else
        FAIL=$((FAIL + 1)); printf '  %s %s (missing %s)\n      %s\n' "$(red FAIL)" "$1" "$2" "$BODY"
    fi
}

id_of() { sed -n 's/.*"id":\([0-9][0-9]*\).*/\1/p' <<<"$BODY" | head -n1; }

echo "FeedRank smoke test -> $BASE_URL"

echo "health"
check "GET /health" 200 GET /health
expect "database reachable" '"db":"ok"'

echo "users"
check "create user A" 201 POST /users "{\"username\":\"smoke_a_$RUN\"}"
A="$(id_of)"
check "create user B" 201 POST /users "{\"username\":\"smoke_b_$RUN\"}"
B="$(id_of)"
check "duplicate username -> 409" 409 POST /users "{\"username\":\"smoke_a_$RUN\"}"
expect "error code is conflict" '"code":"conflict"'
check "invalid username -> 400" 400 POST /users '{"username":"no spaces!"}'
expect "error code is validation_error" '"code":"validation_error"'
check "malformed JSON -> 400" 400 POST /users '{oops'
expect "error code is bad_request" '"code":"bad_request"'
check "list users" 200 GET /users
expect "list contains user A" "smoke_a_$RUN"
check "get unknown user -> 404" 404 GET /users/999999999

echo "posts"
check "create post as A" 201 POST /posts "{\"user_id\":$A,\"content\":\"  smoke post $RUN  \"}"
P="$(id_of)"
expect "content is trimmed" "\"content\":\"smoke post $RUN\""
expect "post has created_at" '"created_at":'
check "empty content -> 400" 400 POST /posts "{\"user_id\":$A,\"content\":\"   \"}"
LONG="$(printf 'x%.0s' $(seq 1 501))"
check "501-char content -> 400" 400 POST /posts "{\"user_id\":$A,\"content\":\"$LONG\"}"
check "negative user_id -> 400" 400 POST /posts '{"user_id":-1,"content":"x"}'
check "unknown author -> 404" 404 POST /posts '{"user_id":999999999,"content":"x"}'

echo "likes"
check "B likes post" 200 POST "/posts/$P/like" "{\"user_id\":$B}"
expect "likes_count is 1" '"likes_count":1'
check "B likes again -> 409" 409 POST "/posts/$P/like" "{\"user_id\":$B}"
check "A unlikes (never liked) -> 409" 409 POST "/posts/$P/unlike" "{\"user_id\":$A}"
check "post still has 1 like" 200 GET "/posts/$P"
expect "likes_count unchanged" '"likes_count":1'

echo "comments"
check "B comments" 201 POST "/posts/$P/comments" "{\"user_id\":$B,\"text\":\"nice\"}"
expect "comment count is 1" '"post_comments_count":1'
check "empty comment -> 400" 400 POST "/posts/$P/comments" "{\"user_id\":$B,\"text\":\"\"}"
check "list comments" 200 GET "/posts/$P/comments"
expect "comment present" '"text":"nice"'

echo "feed"
check "GET /feed with viewer" 200 GET "/feed?limit=100&viewer_id=$B"
expect "feed has ranks" '"rank":1'
expect "feed has scores" '"score":'
expect "viewer's like is flagged" '"liked_by_me":true'
check "non-numeric limit -> 400" 400 GET "/feed?limit=ten"
check "invalid viewer_id -> 400" 400 GET "/feed?viewer_id=abc"
check "post detail with viewer" 200 GET "/posts/$P?viewer_id=$B"
expect "detail liked_by_me" '"liked_by_me":true'

echo "delete"
check "B deletes A's post -> 403" 403 DELETE "/posts/$P" "{\"user_id\":$B}"
check "A deletes post" 200 DELETE "/posts/$P" "{\"user_id\":$A}"
check "deleted post -> 404" 404 GET "/posts/$P"

echo "misc"
check "unknown route -> 404" 404 GET /nope
expect "unknown route is JSON" '"code":"not_found"'

echo
echo "passed: $PASS  failed: $FAIL"
[ "$FAIL" -eq 0 ]
