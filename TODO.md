
# TODO
* Make the `entity_t` a part of the archetype table, rather than the row primary key
* Make thread-safe
* Make `Resource<X>` resources
* Make `Event<E>` event queues on the world.
* Filters: `With<X>` and `Without<X>`
* Optional components: `Optional<X>` parameters, which are null when the entity lacks `X`.
* Transition cache: each archetype remembers its "add X" and "remove X" targets, so repeated moves skip the type_set build and hash lookup.
* Per-call-site query cache: skip the type_set construction and hash on every for_each call.
* Bulk operations: `spawn_with<A, B>(a,b)` to create directly in the final archetype, and `add_components<A,B>` to move once instead of twice.
* Entity reuse: generational ids and a free list, so ids can be recycled and stale handles detected.
* Deferred commands: queue add/remove/destroy during iteration and apply afterwards, which removes the "no structural changes in a system" restriction.
* Raw-buffer pools: replace vector<T> with a type-erased buffer and per-type ops table, for cheaper moves and no virtual calls per component.
* Sparse-set storage for churny components: a per-type opt-in for tags that are added and removed constantly.
* Change detection: per-row version stamps for "changed since last run" queries.
* Parallel systems: access declarations (read/write sets) and a scheduler, plus chunked iteration for threading.
* Serialisation: save and load a world.
