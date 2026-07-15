#!/bin/bash

# FeedRank API Test Suite
# Tests all 7 core functions via curl

set -e

BASE_URL="http://localhost:8080"
DELAY=0.2

echo "🧪 FeedRank API Test Suite"
echo "============================"
echo "Testing server at: $BASE_URL"
echo ""

# Color codes
GREEN='\033[0;32m'
RED='\033[0;31m'
BLUE='\033[0;34m'
NC='\033[0m'

# Test counter
PASSED=0
FAILED=0

test_endpoint() {
    local name=$1
    local method=$2
    local endpoint=$3
    local data=$4
    local expected_code=$5

    echo -n "Testing: $name ... "
    
    if [ "$method" = "GET" ]; then
        response=$(curl -s -w "\n%{http_code}" "$BASE_URL$endpoint")
    else
        response=$(curl -s -w "\n%{http_code}" -X $method "$BASE_URL$endpoint" \
            -H "Content-Type: application/json" \
            -d "$data")
    fi
    
    http_code=$(echo "$response" | tail -n1)
    body=$(echo "$response" | sed '$d')
    
    if [ "$http_code" = "$expected_code" ]; then
        echo -e "${GREEN}✓ PASS${NC} (HTTP $http_code)"
        PASSED=$((PASSED + 1))
    else
        echo -e "${RED}✗ FAIL${NC} (Expected $expected_code, got $http_code)"
        echo "Response: $body"
        FAILED=$((FAILED + 1))
    fi
    
    sleep $DELAY
    echo "$body"
}

echo -e "${BLUE}1. Health Check${NC}"
test_endpoint "Server health" "GET" "/health" "" "200"
echo ""

echo -e "${BLUE}2. User Creation${NC}"
ALICE=$(test_endpoint "Create user alice" "POST" "/users" '{"username":"alice"}' "201")
ALICE_ID=$(echo "$ALICE" | grep -o '"id":[0-9]*' | head -1 | cut -d: -f2)
echo "Alice ID: $ALICE_ID"
echo ""

BOB=$(test_endpoint "Create user bob" "POST" "/users" '{"username":"bob"}' "201")
BOB_ID=$(echo "$BOB" | grep -o '"id":[0-9]*' | head -1 | cut -d: -f2)
echo "Bob ID: $BOB_ID"
echo ""

echo -e "${BLUE}3. Post Creation${NC}"
POST1=$(test_endpoint "Create post 1 (alice)" "POST" "/posts" "{\"user_id\":$ALICE_ID,\"content\":\"Hello FeedRank!\"}" "201")
POST1_ID=$(echo "$POST1" | grep -o '"id":[0-9]*' | head -1 | cut -d: -f2)
echo "Post 1 ID: $POST1_ID"
echo ""

sleep 1

POST2=$(test_endpoint "Create post 2 (bob)" "POST" "/posts" "{\"user_id\":$BOB_ID,\"content\":\"Second post here\"}" "201")
POST2_ID=$(echo "$POST2" | grep -o '"id":[0-9]*' | head -1 | cut -d: -f2)
echo "Post 2 ID: $POST2_ID"
echo ""

sleep 1

POST3=$(test_endpoint "Create post 3 (alice)" "POST" "/posts" "{\"user_id\":$ALICE_ID,\"content\":\"Third post!\"}" "201")
POST3_ID=$(echo "$POST3" | grep -o '"id":[0-9]*' | head -1 | cut -d: -f2)
echo "Post 3 ID: $POST3_ID"
echo ""

echo -e "${BLUE}4. Like Posts${NC}"
test_endpoint "Bob likes post 1" "POST" "/posts/$POST1_ID/like" "{\"user_id\":$BOB_ID}" "200"
echo ""

sleep 0.5

test_endpoint "Alice likes post 2" "POST" "/posts/$POST2_ID/like" "{\"user_id\":$ALICE_ID}" "200"
echo ""

sleep 0.5

test_endpoint "Bob likes post 2 (second like)" "POST" "/posts/$POST2_ID/like" "{\"user_id\":1}" "200"
echo ""

echo -e "${BLUE}5. Add Comments${NC}"
test_endpoint "Bob comments on post 1" "POST" "/posts/$POST1_ID/comments" "{\"user_id\":$BOB_ID,\"text\":\"Great post!\"}" "201"
echo ""

sleep 0.5

test_endpoint "Alice comments on post 2" "POST" "/posts/$POST2_ID/comments" "{\"user_id\":$ALICE_ID,\"text\":\"Love this\"}" "201"
echo ""

sleep 0.5

test_endpoint "Bob comments again on post 2" "POST" "/posts/$POST2_ID/comments" "{\"user_id\":$BOB_ID,\"text\":\"Second comment\"}" "201"
echo ""

echo -e "${BLUE}6. Get Feed (Main Test)${NC}"
test_endpoint "Get top 10 posts" "GET" "/feed?limit=10" "" "200"
echo ""

echo -e "${BLUE}7. Get Specific Post${NC}"
test_endpoint "Get post 1 details" "GET" "/posts/$POST1_ID" "" "200"
echo ""

echo -e "${BLUE}8. Get User Posts${NC}"
test_endpoint "Get alice's posts" "GET" "/users/$ALICE_ID/posts" "" "200"
echo ""

echo -e "${BLUE}9. Unlike Post${NC}"
test_endpoint "Bob unlikes post 2" "POST" "/posts/$POST2_ID/unlike" "{\"user_id\":$BOB_ID}" "200"
echo ""

echo -e "${BLUE}10. Delete Post${NC}"
test_endpoint "Alice deletes post 3" "DELETE" "/posts/$POST3_ID" "{\"user_id\":$ALICE_ID}" "200"
echo ""

echo -e "${BLUE}11. Get Final Feed (After Changes)${NC}"
test_endpoint "Get final feed" "GET" "/feed?limit=5" "" "200"
echo ""

echo "============================"
echo -e "Tests Passed: ${GREEN}$PASSED${NC}"
echo -e "Tests Failed: ${RED}$FAILED${NC}"
echo "============================"

if [ $FAILED -eq 0 ]; then
    echo -e "${GREEN}✓ All tests passed!${NC}"
    exit 0
else
    echo -e "${RED}✗ Some tests failed${NC}"
    exit 1
fi
