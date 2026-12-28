
#ifndef ECS_SCHEDULER_HH
#define ECS_SCHEDULER_HH

#include "ecs/system_set.hh"
#include "ecs/query.hh"
#include "ecs/query_spec.hh"
#include "ecs/schedule.hh"
#include "ecs/hash.hh"

#include <cstddef>
#include <stdexcept>
#include <utility>
#include <functional>
#include <type_traits>
#include <vector>
#include <unordered_set>
#include <unordered_map>

namespace ecs {

    class scheduler {

        struct unique_system_set : ecs::system_set {
            size_t index;
            [[nodiscard]] friend bool operator==(unique_system_set const&, unique_system_set const&) = default;
        };
        friend class std::hash<unique_system_set>;

        struct system_set_constraints {
            std::unordered_set<system_set_id> dependencies;
            std::unordered_set<system_set_id> parents;
        };

        std::vector<schedule::system_entry> systems_;
        std::unordered_map<system_set_id,system_set_constraints> constraints_;

        [[nodiscard]] auto entry_set_id(size_t index) const -> system_set_id {
            return system_set_id{unique_system_set{ .index = index }};
        }

    public:

        class configurer {
            friend scheduler;

            scheduler* scheduler_;
            system_set_id id_;

            explicit configurer(scheduler* sched, system_set_id id)
                : scheduler_{sched}
                , id_{std::move(id)}
            {}

        public:

            template <typename S>
                requires ecs::is_system_set<std::remove_cvref_t<S>>
            auto in_set(S&& set) -> configurer& {
                auto id = system_set_id{std::forward<S>(set)};
                scheduler_->constraints_[id_].parents.insert(id);
                return *this;
            }

            template <typename S>
                requires ecs::is_system_set<std::remove_cvref_t<S>>
            auto before(S&& set) -> configurer& {
                auto id = system_set_id{std::forward<S>(set)};
                scheduler_->constraints_[id].dependencies.insert(id_);
                return *this;
            }

            template <typename S>
                requires ecs::is_system_set<std::remove_cvref_t<S>>
            auto after(S&& set) -> configurer& {
                auto id = system_set_id{std::forward<S>(set)};
                scheduler_->constraints_[id_].dependencies.insert(id);
                return *this;
            }

        };

        template <typename S>
        [[nodiscard]] auto configure(S&& set) -> configurer {
            return configurer{this, system_set_id{std::forward<S>(set)}};
        }

        template <typename F>
        auto add_system(F&& func) -> configurer
        {
            systems_.push_back(schedule::system_entry {
                .spec = query_spec_of(std::type_identity<decltype(std::function{func})>{}),
                .runner = [f = std::forward<F>(func)](world& w, query& q) mutable { q.for_each(w,f); },
            });
            return configurer{ this, entry_set_id(systems_.size()-1) };
        }

        [[nodiscard]] auto build(this auto&& self) -> schedule
        {
            size_t const n = self.systems_.size();

            // 1. Map each system_set to its member systems.

            auto members = std::unordered_map<system_set_id,std::vector<size_t>>{};

            for (size_t i = 0; i < n; ++i) {
                enum class marker { active, visited };
                auto markers = std::unordered_map<system_set_id, marker>{};

                auto const dfs = [&](auto const& dfs, system_set_id const& id) {
                    auto const [it, inserted] = markers.try_emplace(id, marker::active);
                    if (not inserted) {
                        if (it->second == marker::active) throw std::logic_error{"cycle in system nesting"};
                        return; // diamond nesting is fine
                    }

                    members[id].push_back(i);
                    auto& state = it->second; // recursion may rehash

                    auto const constraint = self.constraints_.find(id);
                    if (constraint != self.constraints_.end()) {
                        for (auto const& parent : constraint->second.parents) { dfs(dfs, parent); }
                    }
                    state = marker::visited;
                };
                dfs(dfs, self.entry_set_id(i));
            }

            // 2. Compute the transitive-closed dependency graph.

            // Forall(i,j){ dependent[i][j] <==> systems_[i] "is dependent on" systems_[j] }
            // Forall(i,j,k){ dependent[i][k] and dependent[k][j] ==> dependent[i][j] }

            auto dependent = std::vector<std::vector<bool>>(n, std::vector<bool>(n, false));

            auto const add_dependency = [&](size_t i, size_t j) {
                if (i == j or dependent[j][i]) throw std::logic_error{"cycle in system ordering"};

                for (size_t a = 0; a < n; ++a) if (a == i or dependent[a][i])
                    for (size_t b = 0; b < n; ++b) if (b == j or dependent[j][b])
                {
                    // NB: Maintain transitive closure. (a <= i < j <= b  ==>  a < b)
                    dependent[a][b] = true;
                }
            };

            for (auto const& [set, constraints] : self.constraints_)
                for (auto const& dependency : constraints.dependencies)
            {
                auto const set_members = members.find(set);
                if (set_members == members.end()) { continue; }

                auto const dependency_members = members.find(dependency);
                if (dependency_members == members.end()) { continue; }

                for (size_t i : set_members->second)
                    for (size_t j : dependency_members->second)
                {
                    add_dependency(i,j);
                }
            }

            // 3. Order conflicting systems by insertion.

            for (size_t i = 1; i < n; ++i)
                for (size_t j = i-1; j < n; --j)
            {
                if (not query_spec::is_conflict(self.systems_[i].spec, self.systems_[j].spec)) { continue; }
                if (dependent[i][j] or dependent[j][i]) { continue; }

                add_dependency(i,j);
            }

            // 4. Compute the width of the dependency graph.

            // NB: The length of the longest antichain reduces with every augment
            // to a maximal bipartite matching (Dilworth's and Berge's theorems).
            auto const nomatch = n;
            auto match = std::vector<size_t>(n,nomatch);

            size_t width = n;

            auto const try_augment = [&](auto const& self, std::vector<bool>& seen, size_t i) -> bool
            {
                for (size_t j = 0; j < n; ++j) {
                    if (not dependent[i][j] or seen[j]) { continue; }
                    seen[j] = true;

                    if (match[j] == nomatch or self(self, seen, match[j])) {
                        match[j] = i;
                        return true;
                    }
                }
                return false;
            };

            for (size_t i = 0; i < n; ++i) {
                auto seen = std::vector<bool>(n, false);
                if (try_augment(try_augment, seen, i)) { width -= 1; }
            }

            // 5. Compute the transitive-reduced dependency graph.

            auto graph = std::vector<schedule::graph_node>{};
            graph.assign(n, schedule::graph_node{});

            for (size_t i = 0; i < n; ++i)
                for (size_t j = 0; j < n; ++j)
            {
                if (not dependent[i][j]) { continue; }

                bool reducible = false;
                for (size_t k = 0; k < n and not reducible; ++k) {
                    reducible |= dependent[i][k] and dependent[k][j];
                }
                if (reducible) { continue; }

                graph[j].dependents.push_back(i);
                graph[i].dependency_count += 1;
            }

            // 6. Construct and return the schedule.

            return schedule{ std::forward_like<decltype(self)>(self.systems_), std::move(graph), width };
        }

    };

} // namespace

template <>
struct std::hash<ecs::scheduler::unique_system_set> {
    [[nodiscard]] auto operator()(ecs::scheduler::unique_system_set const& set) const noexcept -> size_t {
        return ecs::hasher{}.combine(set.index).value();
    }
};

#endif /* ECS_SCHEDULER_HH */
