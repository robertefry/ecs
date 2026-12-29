
# TODO

## Features

- [ ] `Event<E>` immediate-mode event queues
- [ ] `Message<M>` delayed-mode message queues
- [ ] `Commands` deferred command queue
- [ ] Serialisation: save and load a world.

## Implemented
- [x] `Local<T>` per-system local bookkeeping
  This is already provided by stateful systems.
  ```cpp
  struct MySystem {
    int calls = 0;
    void operator()(Component&) {
        calls += 1; // `calls` is a system-local.
    }
  };
  schedule.add_system(MySystem{});
  ```
  ```cpp
  schedule.add_system([count = 0uz](Component&) mutable {
    count += 1; // `count` is a system-local.
  })
  ```

# TODO (not reviewed)

- [ ] Make thread-safe
- [ ] Transition cache: each archetype remembers its "add X" and "remove X" targets, so repeated moves skip the type_set build and hash lookup.
- [ ] Per-call-site query cache: skip the type_set construction and hash on every for_each call.
- [ ] Bulk operations: `spawn_with<A, B>(a,b)` to create directly in the final archetype, and `add_components<A,B>` to move once instead of twice.
- [ ] Entity reuse: generational ids and a free list, so ids can be recycled and stale handles detected.
- [ ] Raw-buffer pools: replace vector<T> with a type-erased buffer and per-type ops table, for cheaper moves and no virtual calls per component.
- [ ] Sparse-set storage for churny components: a per-type opt-in for tags that are added and removed constantly.
- [ ] Change detection: per-row version stamps for "changed since last run" queries.

## Before new features

- [ ] Tests for `build()`
  - [ ] `before`/`after` directions
  - [ ] Explicit ordering overrides a conflict
  - [ ] Transitive ordering
  - [ ] Conflict chain reduces to n-1 edges
  - [ ] Empty set is a no-op
  - [ ] Nesting diamond is accepted
  - [ ] Ordering cycle is rejected
  - [ ] Nesting cycle is rejected
- [ ] Pending fixes
  - [ ] `world` befriends `schedule` (or make `query_for` public)
  - [ ] Move `system_entry_set` to namespace scope, define `std::hash` before `scheduler`
  - [ ] Drop `owner` from `system_entry_set`
  - [ ] `system_set_id`: `shared_ptr` instead of `unique_ptr`
  - [ ] Replace cycle asserts with a throw/abort and a message
  - [ ] Include `query.hh`, `query_spec.hh`, `hash.hh` in `scheduler.hh`

## Features (in order)

- [ ] Deferred commands (`commands` system parameter: spawn, despawn, add, remove, ...)
  - [ ] Per-system command buffer, drained in system order for determinism
  - [ ] Default: apply at end of schedule
  - [ ] Opt-in explicit sync point: an exclusive system that conflicts with everything
  - [ ] `commands` is not a component fetch in `query_spec`
  - [ ] Refresh cached queries (`continue_scan`) after each sync point
  - [ ] Skip automatic sync points for now
- [ ] Cached queries in the schedule
- [ ] Thread pool (replace per-run thread spawning)
- [ ] `run_if` conditional execution (a skipped system must still release its dependents)
- [ ] Set chaining convenience (`.chain()`)
- [ ] Plugin system

## Later

- [ ] System names for diagnostics (cycle messages)
- [ ] Ambiguity report: conflicting systems that nothing orders
