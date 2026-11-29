// src/skills/dep_graph.cpp — YOU IMPLEMENT. Spec §6.2.

#include "skills/dep_graph.h"
#include <algorithm>
#include <functional>
#include <queue>
#include <unordered_set>

bool DepGraph::add_node(const std::string& name) {

    return requires_.emplace(name, std::vector<std::string>{}).second;
}

bool DepGraph::add_edge(const std::string& from, const std::string& to) {
    auto it = requires_.find(from);

    if (it == requires_.end())
    {
        return false;
    }

    auto& requirements = it->second;

    if (std::find(requirements.begin(), requirements.end(), to) != requirements.end())
    {
        return false;
    }

    requirements.push_back(to);
    required_by_[to].push_back(from);

    return true;
}

bool DepGraph::has_node(const std::string& name) const {
    return requires_.find(name) != requires_.end();
}

std::size_t DepGraph::node_count() const noexcept {
    return requires_.size();
}

const std::vector<std::string>& DepGraph::requirements(const std::string& name) const {
    static const std::vector<std::string> kNone;
    auto it = requires_.find(name);

    if (it == requires_.end())
    {
        return kNone;
    }

    return it->second;
}

bool DepGraph::dfs(const std::string& node,std::unordered_map<std::string, Color>& colors,std::vector<std::string>& path,std::vector<std::string>& order,std::string* error) const
{
    colors[node] = Color::Gray;
    path.push_back(node);

    for (const std::string& requirement : requirements(node))
    {
        if (!has_node(requirement))
        {
            *error = "missing: " + requirement + " (required by " + node + ")";
            return false;
        }

        auto colorEntry = colors.find(requirement);
        Color color = Color::White;

        if (colorEntry != colors.end())
        {
            color = colorEntry->second;
        }

        if (color == Color::Gray)
        {
            *error = "cycle: ";
            auto cycleStart = std::find(path.begin(), path.end(), requirement);

            for (auto it = cycleStart; it != path.end(); ++it)
            {
                *error += *it + " -> ";
            }

            *error += requirement;
            return false;
        }

        if (color == Color::White && !dfs(requirement, colors, path, order, error))
        {
            return false;
        }
    }

    path.pop_back();
    colors[node] = Color::Black;
    order.push_back(node);
    return true;
}

bool DepGraph::order_from(const std::string& root, std::vector<std::string>* out,
                          std::string* error) const {
    // TODO: DFS with three colors (white / gray = on the current path /
    // black = finished). Spec §6.2 gives the exact error strings, and
    // Appendix D traces the diamond.
    // Clues:
    //  * Keep a vector<string> path of the gray nodes: push_back when a node
    //    turns gray, pop_back when it turns black. When an edge reaches a
    //    gray node x, the cycle is the part of path from x to the end, then
    //    x again. Check yourself with a>b, a>c, c>a: the answer is
    //    "cycle: a -> c -> a" (b is already finished and must not appear).
    //  * Append a node to *out when it turns BLACK (after its requirements),
    //    never when it turns gray.
    //  * Order of checks for each edge: missing node, then gray (cycle),
    //    then white (visit). Black: skip, that is not a cycle.
    //  * Separators are exactly " -> " (space, dash, greater-than, space).
    if (!has_node(root))
    {
        *error = "unknown: " + root;
        return false;
    }

    std::unordered_map<std::string, Color> colors;
    std::vector<std::string> path;
    std::vector<std::string> order;

    if (!dfs(root, colors, path, order, error))
    {
        return false;
    }

    *out = order;
    return true;
}

std::vector<std::string> DepGraph::dependents(const std::string& name) const {
    std::vector<std::string> result;
    std::unordered_set<std::string> seen;
    std::queue<std::string> pending;

    seen.insert(name);
    pending.push(name);

    while (!pending.empty())
    {
        const std::size_t levelSize = pending.size();
        std::vector<std::string> nextLevel;

        for (std::size_t i = 0; i < levelSize; i++)
        {
            std::string skill = pending.front();
            pending.pop();

            auto it = required_by_.find(skill);

            if (it == required_by_.end())
            {
                continue;
            }

            for (const std::string& dependent : it->second)
            {
                if (seen.insert(dependent).second)
                {
                    pending.push(dependent);
                    nextLevel.push_back(dependent);
                }
            }
        }

        std::sort(nextLevel.begin(), nextLevel.end());
        for (const std::string& d : nextLevel)
        {
            result.push_back(d);
        }
    }

    return result;
}
