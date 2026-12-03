// tests/final/test_final.cpp — YOUR TEST SUITE (spec §8).
//
// You need at least 20 tests. The 8 examples below are given and count:
//   Memory  (4): heap, lru, bst, ctx
//   Policy  (2): pol x2
//   Skills  (2): graph, index
// Write at least 12 more of your own, covering the list in spec §8.
// Name tests <area>_<what> with the areas heap, lru, bst, ctx, pol, graph,
// index, so the summary groups them.
//
//   ./build/test_final              run everything
//   ./build/test_final lru_         only tests whose names start with lru_
//   ./build/test_final =lru_evicts_least_recently_used    one test, exactly
//   ./build/test_final --list       list test names
//
// If a sanitizer error (ASan/UBSan) aborts the run, the tests after it do
// not run: rerun the failing test alone with =its_name and read the FIRST
// stack frame that is in your own file.
//
// CHECK_EQ(a, b) prints both values when it fails (vectors too), so prefer
// it over CHECK(a == b).
//
// Helpers you can use (tests/test_helpers.h): TempDir, write_text,
// write_skill, FixedPolicy, ScriptedConfirmer, LinesInput, StringOutput,
// parse_ok, args1. ManualClock is in policy/policy.h.

#include "../mini_test.h"
#include "../test_helpers.h"

#include "memory/context_builder.h"
#include "memory/memory_index.h"
#include "memory/memory_store.h"
#include "policy/policies.h"
#include "policy/policy_chain.h"
#include "skills/dep_graph.h"
#include "skills/skill_catalog.h"
#include "skills/skill_index.h"
#include "util/lru_cache.h"
#include "util/min_heap.h"

#include <cstdint>
#include <memory>
#include <string>
#include <utility>
#include <vector>
#include <iostream>

// =========================================================================
// Memory — 4 examples
// =========================================================================

// Example 1 (heap): items come back smallest first, duplicates included.
TEST(heap_pops_in_order) {
    MinHeap<int> h;
    for (int x : {5, 1, 4, 1, 3}) h.push(x);
    CHECK_EQ(h.size(), std::size_t{5});
    CHECK_EQ(h.top(), 1);
    std::vector<int> got;
    while (!h.empty()) got.push_back(h.pop());
    CHECK_EQ(got, (std::vector<int>{1, 1, 3, 4, 5}));
}

// Example 2 (lru): the least recently USED entry is evicted, and get()
// counts as a use.
TEST(lru_evicts_least_recently_used) {
    LruCache<std::string, int> c(2);
    c.put("a", 1);
    c.put("b", 2);
    REQUIRE(c.get("a") != nullptr);   // "a" is now the most recent
    c.put("c", 3);                    // full: "b" must go
    CHECK(c.contains("a"));
    CHECK(!c.contains("b"));
    CHECK_EQ(c.keys_mru_to_lru(), (std::vector<std::string>{"c", "a"}));
    CHECK_EQ(c.stats().evictions, std::size_t{1});
}

// Example 3 (bst): removing a node with two children keeps the tree sorted,
// keeps every other record, and lowers size() by exactly one.
TEST(bst_remove_two_children) {
    MemoryIndex t;
    for (std::uint64_t id : {50, 30, 70, 60, 80}) REQUIRE(t.insert(MemoryRecord{id, "m" + std::to_string(id)}));
    REQUIRE(t.remove(70));
    std::vector<std::uint64_t> ids;
    t.for_each_in_order([&](const MemoryRecord& r) { ids.push_back(r.id); });
    CHECK_EQ(ids, (std::vector<std::uint64_t>{30, 50, 60, 80}));
    CHECK(t.find(70) == nullptr);
    REQUIRE(t.find(80) != nullptr);
    CHECK_EQ(t.find(80)->text, std::string("m80"));
    CHECK_EQ(t.size(), std::size_t{4});
}

// Example 4 (ctx): the worked example in spec §4.4.
TEST(ctx_spec_example) {
    std::vector<ContextItem> items{
        {Role::System, 10, false},     // 0  protected
        {Role::User, 10, false},       // 1
        {Role::Assistant, 10, false},  // 2  dropped 3rd (oldest assistant)
        {Role::Tool, 10, false},       // 3  dropped 1st
        {Role::Assistant, 10, false},  // 4
        {Role::Tool, 10, false},       // 5  dropped 2nd
        {Role::User, 10, false},       // 6  recent: protected
        {Role::Assistant, 10, false}}; // 7  recent: protected
    ContextPlan p = select_context(items, 50, 2);
    CHECK_EQ(p.keep, (std::vector<std::size_t>{0, 1, 4, 6, 7}));
    CHECK_EQ(p.total_tokens, std::size_t{50});
    CHECK(!p.over_budget);
}

// =========================================================================
// Policy — 2 examples
// =========================================================================

// Example 5 (pol): the sliding window. A request exactly `window` seconds
// after an allowed one no longer counts it.
TEST(pol_rate_limit_window_boundary) {
    ManualClock clock(100);
    RateLimitPolicy p(2, 10.0, clock);   // at most 2 per 10 s
    CommandRequest req;
    req.program = "ls";
    CHECK(p.evaluate(req).kind == Decision::Kind::Allow);   // t = 100
    clock.advance(1);
    CHECK(p.evaluate(req).kind == Decision::Kind::Allow);   // t = 101
    clock.advance(1);
    CHECK(p.evaluate(req).kind == Decision::Kind::Deny);    // t = 102: two in the window
    clock.advance(8);
    CHECK(p.evaluate(req).kind == Decision::Kind::Allow);   // t = 110: 100 has left (110 - 100 = 10)
    CHECK(p.tracked() <= 2u);
}

// Example 6 (pol): first Deny wins and later policies are not asked; with no
// Deny, the FIRST Ask is returned unchanged.
TEST(pol_chain_first_deny_stops_first_ask_wins) {
    auto ask1 = std::make_unique<FixedPolicy>(Decision::Kind::Ask, "ask1");
    auto ask2 = std::make_unique<FixedPolicy>(Decision::Kind::Ask, "ask2");
    PolicyChain chain;
    REQUIRE(chain.add(std::make_unique<FixedPolicy>(Decision::Kind::Allow, "ok")));
    REQUIRE(chain.add(std::move(ask1)));
    REQUIRE(chain.add(std::move(ask2)));
    CommandRequest req;
    req.program = "git";
    Decision d = chain.evaluate(req);
    CHECK(d.kind == Decision::Kind::Ask);
    CHECK_EQ(d.policy, std::string("ask1"));

    auto deny = std::make_unique<FixedPolicy>(Decision::Kind::Deny, "no");
    auto after = std::make_unique<FixedPolicy>(Decision::Kind::Allow, "after");
    FixedPolicy* after_ptr = after.get();   // still valid: the chain owns it now
    REQUIRE(chain.add(std::move(deny)));
    REQUIRE(chain.add(std::move(after)));
    d = chain.evaluate(req);
    CHECK(d.kind == Decision::Kind::Deny);
    CHECK_EQ(d.policy, std::string("no"));
    CHECK_EQ(after_ptr->calls, 0);     // never evaluated: the chain stopped at the Deny
}

// =========================================================================
// Skills — 2 examples
// =========================================================================

// Example 7 (graph): post-order load order, and a cycle message that lists
// only the nodes still on the DFS path (b is already finished).
TEST(graph_order_and_cycle_message) {
    DepGraph g;
    for (const char* n : {"a", "b", "c", "d"}) g.add_node(n);
    g.add_edge("a", "b");   // a requires b
    g.add_edge("a", "c");
    g.add_edge("b", "d");
    g.add_edge("c", "d");   // diamond: d is reached twice, but it is not a cycle
    std::vector<std::string> order;
    std::string error;
    REQUIRE(g.order_from("a", &order, &error));
    CHECK_EQ(order, (std::vector<std::string>{"d", "b", "c", "a"}));

    g.add_edge("c", "a");   // now a -> c -> a is a cycle
    CHECK(!g.order_from("a", &order, &error));
    CHECK_EQ(error, std::string("cycle: a -> c -> a"));
}

// Example 8 (index): rank by number of distinct query words; ties go to the
// smaller doc id.
TEST(index_ranking_and_ties) {
    SkillIndex ix;
    ix.add(0, "format numbers");
    ix.add(1, "csv report with table and numbers");
    ix.add(2, "table format");
    ix.add(3, "unrelated");
    CHECK_EQ(ix.search("csv table numbers", 10), (std::vector<std::size_t>{1, 0, 2}));
    CHECK_EQ(ix.search("format table", 1), (std::vector<std::size_t>{2}));
    REQUIRE(ix.postings("numbers") != nullptr);
    CHECK_EQ(*ix.postings("numbers"), (std::vector<std::size_t>{0, 1}));
}

// =========================================================================
// Your tests (at least 12 more). Spec §8 lists what they must cover.
// =========================================================================

TEST(heap_empty_top_and_pop_throw)
{
    MinHeap<int> heap;

    CHECK_THROWS(heap.top(), std::out_of_range); //top and pop should both throw on an empty heap
    CHECK_THROWS(heap.pop(), std::out_of_range);
}

TEST(heap_top_k_zero_returns_empty)
{
    const std::vector<int> items{5, 1, 9};

    CHECK_EQ(top_k(items, 0).empty(), true); //k is 0 so the result should be empty
}

TEST(heap_top_k_returns_all_when_k_exceeds_size)
{
    const std::vector<int> items{5, 1, 9};

    CHECK_EQ(top_k(items, 5), (std::vector<int>{9, 5, 1})); //should return all 3 numbers biggest first
}

TEST(heap_top_k_matches_full_sort)
{
    std::srand(309); //constant seed
    std::vector<int> items(100000); //100k items

    for (int& item : items)
    {
        item = std::rand(); //randomize data
    }

    std::vector<int> sorted = items;

    const auto heapStart = std::chrono::steady_clock::now();

    const std::vector<int> actual = top_k(items, 10); // top_k, k = 10 with nested timer

    const auto heapEnd = std::chrono::steady_clock::now();

    const auto sortStart = std::chrono::steady_clock::now();

    std::sort(sorted.begin(), sorted.end(), std::greater<int>()); // std::sort with nested timer

    const auto sortEnd = std::chrono::steady_clock::now();


    sorted.resize(10); //only keep the 10 largest after timing the sort
    CHECK_EQ(actual, sorted); //check match

    const std::chrono::duration<double, std::milli> heapTime = heapEnd - heapStart;
    const std::chrono::duration<double, std::milli> sortTime = sortEnd - sortStart;

    std::cout << "top_k (k = 10): " << heapTime.count() << " ms\n";
    std::cout << "std::sort: " << sortTime.count() << " ms\n";
}

TEST(lru_put_updates_existing_key_without_eviction)
{
    LruCache<std::string, int> cache(2); //size 2 lru
    cache.put("a", 1);
    cache.put("b", 2);

    cache.put("a", 10); //should change a from lru to mru and not change eviction count

    CHECK_EQ(cache.keys_mru_to_lru(), (std::vector<std::string>{"a", "b"})); //checking order
    CHECK_EQ(cache.stats().evictions, std::size_t{0}); //updating a should not evict b

    const int* value = cache.get("a"); //check value is preserved
    REQUIRE(value != nullptr);
    CHECK_EQ(*value, 10);
}

TEST(lru_zero_capacity_stays_empty)
{
    LruCache<std::string, int> cache(0);
    cache.put("a", 1); //a should not get stored

    CHECK_EQ(cache.size(), std::size_t{0});
    CHECK_EQ(cache.get("a"), nullptr);
    CHECK_EQ(cache.stats().misses, std::size_t{1}); //getting a still counts as a miss
    CHECK_EQ(cache.stats().evictions, std::size_t{0});
}

TEST(lru_one_capacity_evicts_old_entry)
{
    LruCache<std::string, int> cache(1);
    cache.put("a", 1);
    cache.put("b", 2); //b takes the only spot

    CHECK_EQ(cache.keys_mru_to_lru(), (std::vector<std::string>{"b"}));
    CHECK_EQ(cache.get("a"), nullptr);

    const int* value = cache.get("b");
    REQUIRE(value != nullptr);
    CHECK_EQ(*value, 2);

    CHECK_EQ(cache.stats().hits, std::size_t{1}); //one hit, one miss and one eviction
    CHECK_EQ(cache.stats().misses, std::size_t{1});
    CHECK_EQ(cache.stats().evictions, std::size_t{1});
}

TEST(lru_erase_head_middle_and_tail)
{
    LruCache<std::string, int> cache(4);
    cache.put("a", 1);
    cache.put("b", 2);
    cache.put("c", 3);
    cache.put("d", 4);

    CHECK_EQ(cache.erase("d"), true); //erase head
    CHECK_EQ(cache.keys_mru_to_lru(), (std::vector<std::string>{"c", "b", "a"}));

    CHECK_EQ(cache.erase("b"), true); //erase middle node
    CHECK_EQ(cache.keys_mru_to_lru(), (std::vector<std::string>{"c", "a"}));

    CHECK_EQ(cache.erase("a"), true); //erasing tail
    CHECK_EQ(cache.keys_mru_to_lru(), (std::vector<std::string>{"c"}));

    CHECK_EQ(cache.contains("c"), true); //c should be the only key left
    CHECK_EQ(cache.contains("d"), false);
    CHECK_EQ(cache.contains("b"), false);
    CHECK_EQ(cache.contains("a"), false);

    CHECK_EQ(cache.stats().evictions, std::size_t{0}); //erase should not count as an eviction
}

TEST(bst_remove_root_with_one_child)
{
    MemoryIndex tree;
    REQUIRE(tree.insert(MemoryRecord{50, "root"}));
    REQUIRE(tree.insert(MemoryRecord{30, "child"}));

    CHECK_EQ(tree.remove(50), true); //30 should become the new root

    CHECK_EQ(tree.find(50), nullptr);
    CHECK_EQ(tree.find(30) != nullptr, true);
    CHECK_EQ(tree.size(), std::size_t{1});
    CHECK_EQ(tree.height(), std::size_t{1});
}

TEST(bst_remove_nonroot_with_one_child)
{
    MemoryIndex tree;
    REQUIRE(tree.insert(MemoryRecord{50, "root"}));
    REQUIRE(tree.insert(MemoryRecord{30, "parent"}));
    REQUIRE(tree.insert(MemoryRecord{40, "child"}));

    CHECK_EQ(tree.remove(30), true); //40 should take 30's spot under 50

    CHECK_EQ(tree.find(30), nullptr);
    CHECK_EQ(tree.find(50) != nullptr, true);
    CHECK_EQ(tree.find(40) != nullptr, true);
    CHECK_EQ(tree.size(), std::size_t{2}); 
    CHECK_EQ(tree.height(), std::size_t{2});
}

TEST(bst_remove_leaf)
{
    MemoryIndex tree;
    REQUIRE(tree.insert(MemoryRecord{50, "root"}));
    REQUIRE(tree.insert(MemoryRecord{30, "left leaf"}));
    REQUIRE(tree.insert(MemoryRecord{70, "right leaf"}));

    CHECK_EQ(tree.remove(30), true); //only remove the left leaf

    CHECK_EQ(tree.find(30), nullptr);
    CHECK_EQ(tree.find(50) != nullptr, true);
    CHECK_EQ(tree.find(70) != nullptr, true);
    CHECK_EQ(tree.size(), std::size_t{2});
}

TEST(bst_rejects_duplicate_id)
{
    MemoryIndex tree;
    REQUIRE(tree.insert(MemoryRecord{50, "original"}));

    CHECK_EQ(tree.insert(MemoryRecord{50, "duplicate"}), false); //same id should get rejected
    CHECK_EQ(tree.size(), std::size_t{1});

    const MemoryRecord* record = tree.find(50);
    REQUIRE(record != nullptr);
    CHECK_EQ(record->text, std::string("original")); //original text should stay the same
}

TEST(bst_in_order_ids_are_sorted)
{
    MemoryIndex tree;

    for (std::uint64_t id : {50, 70, 30, 60, 40})
    {
        REQUIRE(tree.insert(MemoryRecord{id, "record"}));
    }

    std::vector<std::uint64_t> ids;

    tree.for_each_in_order([&ids](const MemoryRecord& record)
    {
        ids.push_back(record.id);
    });

    CHECK_EQ(ids.size(), std::size_t{5}); //should visit all 5 records

    for (std::size_t i = 1; i < ids.size(); ++i)
    {
        CHECK_EQ(ids[i - 1] < ids[i], true); // starting at second term check previous term is stictly less not equal due to no duplicates
    }
}

TEST(bst_height_matches_hand_drawn_tree)
{
    MemoryIndex tree;
    REQUIRE(tree.insert(MemoryRecord{50, "root"}));
    REQUIRE(tree.insert(MemoryRecord{30, "left child"}));
    REQUIRE(tree.insert(MemoryRecord{70, "right child"}));
    REQUIRE(tree.insert(MemoryRecord{20, "left leaf"}));

    /*      50
           /  \
         30    70
        /
       20
    
    Longest path: 50 -> 30 -> 20
    Height: 3 nodes */
    CHECK_EQ(tree.height(), std::size_t{3}); //count nodes on the longest path
}

TEST(bst_height_ordered_vs_shuffled)
{
    MemoryIndex orderedTree;
    MemoryIndex shuffledTree;
    std::vector<std::uint64_t> ids;

    for (std::uint64_t id = 1; id <= 1000; ++id) //creating in order records
    {
        ids.push_back(id);
        REQUIRE(orderedTree.insert(MemoryRecord{id, "record"}));
    }

    std::srand(309);

    for (std::size_t remaining = ids.size(); remaining > 1; --remaining) //shuffling for loop
    {
        const std::size_t randomIndex = static_cast<std::size_t>(std::rand()) % remaining;
        std::swap(ids[remaining - 1], ids[randomIndex]);
    }

    for (std::uint64_t id : ids)
    {
        REQUIRE(shuffledTree.insert(MemoryRecord{id, "record"}));
    }

    const std::size_t orderedHeight = orderedTree.height();
    const std::size_t shuffledHeight = shuffledTree.height();

    CHECK_EQ(orderedHeight, std::size_t{1000}); //ordered inserts make a chain

    std::cout << "BST height with ordered IDs: " << orderedHeight << '\n';
    std::cout << "BST height with shuffled IDs: " << shuffledHeight << '\n';
}

TEST(ctx_protected_items_survive_when_over_budget)
{
    const std::vector<ContextItem> items{
        {Role::System, 10, false},    // 0: Keep because system messages are protected.
        {Role::Tool, 10, true},       // 1: Keep because pinned messages are protected.
        {Role::Assistant, 10, false}, // 2: Drop because it has no protection.
        {Role::Tool, 10, false}       // 3: Keep because it is the most recent message.
    };

    const ContextPlan plan = select_context(items, 20, 1); //budget is 20 and the last message is protected

    CHECK_EQ(plan.keep, (std::vector<std::size_t>{0, 1, 3}));

    CHECK_EQ(plan.total_tokens, std::size_t{30});

    // 30 still exceeds 20, and every remaining message is protected.
    CHECK_EQ(plan.over_budget, true);
}

TEST(pol_allowlist_requires_exact_program_match)
{
    AllowlistPolicy policy({"git"});
    CommandRequest req;

    req.program = "git";
    CHECK_EQ(policy.evaluate(req).kind, Decision::Kind::Allow);

    req.program = "git-extra"; //a partial match should still get denied
    CHECK_EQ(policy.evaluate(req).kind, Decision::Kind::Deny);
}

TEST(pol_argument_pattern_blocks_matching_command)
{
    ArgumentPatternPolicy policy({"git st", ""});
    CommandRequest req;
    req.program = "git";

    req.args = {"status"}; //git status contains git st
    CHECK_EQ(policy.evaluate(req).kind, Decision::Kind::Deny);

    req.args = {"log"}; //the empty pattern should be ignored
    CHECK_EQ(policy.evaluate(req).kind, Decision::Kind::Allow);
}

TEST(pol_confirm_asks_only_for_listed_programs)
{
    ConfirmPolicy policy({"git"});
    CommandRequest req;

    req.program = "git"; //git is on the confirmation list
    CHECK_EQ(policy.evaluate(req).kind, Decision::Kind::Ask);

    req.program = "ls"; //ls should be allowed without asking
    CHECK_EQ(policy.evaluate(req).kind, Decision::Kind::Allow);
}

TEST(pol_nested_chain_preserves_leaf_decision)
{
    auto inner = std::make_unique<PolicyChain>();
    REQUIRE(inner->add(std::make_unique<FixedPolicy>(Decision::Kind::Deny, "inner_deny")));

    PolicyChain outer;
    REQUIRE(outer.add(std::make_unique<FixedPolicy>(Decision::Kind::Allow, "outer_allow")));
    REQUIRE(outer.add(std::move(inner))); //add the inner chain as a policy

    CommandRequest req;
    req.program = "git";

    const Decision decision = outer.evaluate(req);

    CHECK_EQ(decision.kind, Decision::Kind::Deny);
    CHECK_EQ(decision.policy, std::string("inner_deny")); //the deny should still be from inner_deny
}

TEST(graph_chain_loads_requirements_first)
{
    DepGraph graph;
    REQUIRE(graph.add_node("a"));
    REQUIRE(graph.add_node("b"));
    REQUIRE(graph.add_node("c"));

    REQUIRE(graph.add_edge("a", "b"));
    REQUIRE(graph.add_edge("b", "c"));

    std::vector<std::string> order;
    std::string error;

    REQUIRE(graph.order_from("a", &order, &error));
    CHECK_EQ(order, (std::vector<std::string>{"c", "b", "a"})); //c loads first and a loads last
}

TEST(graph_self_loop_reports_cycle)
{
    DepGraph graph;
    REQUIRE(graph.add_node("a"));
    REQUIRE(graph.add_edge("a", "a")); //a requires itself

    std::vector<std::string> order;
    std::string error;

    CHECK_EQ(graph.order_from("a", &order, &error), false);
    CHECK_EQ(error, std::string("cycle: a -> a"));
}

TEST(graph_three_node_cycle_reports_exact_message)
{
    DepGraph graph;
    REQUIRE(graph.add_node("a"));
    REQUIRE(graph.add_node("b"));
    REQUIRE(graph.add_node("c"));

    REQUIRE(graph.add_edge("a", "b"));
    REQUIRE(graph.add_edge("b", "c"));
    REQUIRE(graph.add_edge("c", "a")); //this edge closes the cycle

    std::vector<std::string> order;
    std::string error;

    CHECK_EQ(graph.order_from("a", &order, &error), false);
    CHECK_EQ(error, std::string("cycle: a -> b -> c -> a"));
}

TEST(graph_missing_requirement_reports_exact_message)
{
    DepGraph graph;
    REQUIRE(graph.add_node("a"));
    REQUIRE(graph.add_node("b"));

    REQUIRE(graph.add_edge("a", "b"));
    REQUIRE(graph.add_edge("b", "gone")); //gone was never added as a node

    std::vector<std::string> order;
    std::string error;

    CHECK_EQ(graph.order_from("a", &order, &error), false);
    CHECK_EQ(error, std::string("missing: gone (required by b)"));
}

TEST(graph_dependents_orders_by_distance_then_name)
{
    DepGraph graph;
    REQUIRE(graph.add_node("a"));
    REQUIRE(graph.add_node("b"));
    REQUIRE(graph.add_node("c"));
    REQUIRE(graph.add_node("aa"));

    REQUIRE(graph.add_edge("c", "a")); //add c first to check alphabetical order
    REQUIRE(graph.add_edge("b", "a"));
    REQUIRE(graph.add_edge("aa", "b"));

    CHECK_EQ(graph.dependents("a"), (std::vector<std::string>{"b", "c", "aa"})); //aa goes last because it is farther away
}

TEST(index_postings_include_each_document_once)
{
    SkillIndex index;
    index.add(0, "heap heap heap"); //repeat heap in the same document
    index.add(1, "heap cache");

    const std::vector<std::size_t>* postings = index.postings("heap");

    REQUIRE(postings != nullptr);
    CHECK_EQ(*postings, (std::vector<std::size_t>{0, 1})); //doc 0 should only show up once
}

TEST(index_benchmark_against_linear_search)
{
    const std::vector<std::string> topics{
        "heap", "cache", "graph", "tree", "queue", "sort", "table", "format"
    };

    const std::vector<std::string> queries{
        "heap cache", "graph", "tree queue", "table format", "missing"
    };

    std::srand(309); //constant seed

    for (std::size_t docCount : {100, 1000, 5000})
    {
        SkillIndex index;
        std::vector<std::string> docs;

        // Generate the documents and build the index before timing.
        for (std::size_t id = 0; id < docCount; ++id)
        {
            const std::size_t firstIndex = static_cast<std::size_t>(std::rand()) % topics.size();
            const std::size_t secondIndex = static_cast<std::size_t>(std::rand()) % topics.size();

            docs.push_back("skill guide " + topics[firstIndex] + " " + topics[secondIndex]);
            index.add(id, docs.back());
        }

        std::chrono::duration<double, std::micro> indexTime{0};
        std::chrono::duration<double, std::micro> linearTime{0};

        for (const std::string& query : queries)
        {
            const auto indexStart = std::chrono::steady_clock::now();
            const auto indexedResults = index.search(query, 10);
            const auto indexEnd = std::chrono::steady_clock::now();
            indexTime += indexEnd - indexStart;

            const auto linearStart = std::chrono::steady_clock::now();
            const auto linearResults = linear_search(docs, query, 10);
            const auto linearEnd = std::chrono::steady_clock::now();
            linearTime += linearEnd - linearStart;

            CHECK_EQ(indexedResults, linearResults); //check match after timing
        }

        std::cout << docCount << " documents (average per query)\n";
        std::cout << "  search: " << indexTime.count() / queries.size() << " us\n";
        std::cout << "  linear_search: " << linearTime.count() / queries.size() << " us\n";
    }
}

int main(int argc, char** argv) { return mt::run_all(argc, argv); }
