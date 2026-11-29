// src/skills/skill_index.cpp — YOU IMPLEMENT. Spec §6.3.

#include "skills/skill_index.h"
#include "util/min_heap.h"
#include "util/text.h"
#include <algorithm>

void SkillIndex::add(std::size_t doc_id, std::string_view text) {
    for (const std::string& word : unique_tokens(text))
    {
        postings_[word].push_back(doc_id);
    }
}

const std::vector<std::size_t>* SkillIndex::postings(std::string_view word) const {
    auto it = postings_.find(std::string(word));

    if (it == postings_.end())
    {
        return nullptr;
    }

    return &it->second;
}

std::size_t SkillIndex::word_count() const noexcept {
    // TODO
    return postings_.size();
}

//comparator function for my search function
using ScoredDoc = std::pair<std::size_t, std::size_t>;
static bool worse_match(const ScoredDoc& a, const ScoredDoc& b)
{
    if (a.first != b.first)
    {
        return a.first < b.first;
    }

    return a.second > b.second;
}

std::vector<std::size_t> SkillIndex::search(std::string_view query, std::size_t k) const {
    if (k == 0)
    {
        return {};
    }

    std::unordered_map<std::size_t, std::size_t> scores;

    for (const std::string& word : unique_tokens(query))
    {
        const auto* docIds = postings(word);

        if (docIds == nullptr)
        {
            continue;
        }

        for (std::size_t docId : *docIds)
        {
            ++scores[docId];
        }
    }

    using ScoredDoc = std::pair<std::size_t, std::size_t>;
    std::vector<ScoredDoc> matches;

    for (const auto& entry : scores)
    {
        matches.push_back({entry.second, entry.first});
    }

    std::vector<std::size_t> result;

    for (const ScoredDoc& match : top_k(matches, k, worse_match))
    {
        result.push_back(match.second);
    }

    return result;
}
