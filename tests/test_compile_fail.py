import pathlib
import shlex
import subprocess
import argparse
import tempfile


parser = argparse.ArgumentParser()
parser.add_argument("--compiler", required=True)
parser.add_argument("--frontend", default="")
parser.add_argument("--compiler-arg1", default="")
parser.add_argument("--standard", required=True)
parser.add_argument("--extensions", required=True)
parser.add_argument("--include-dir", required=True)
parser.add_argument("--cxx-flags", default="")
parser.add_argument("--config-cxx-flags", default="")
args = parser.parse_args()

cases = {
    "spawn": ("""
        #include <ecs/world.hh>
        struct PointerComponent {};
        int main() {
            ecs::world world;
            world.spawn(static_cast<PointerComponent*>(nullptr));
        }
    """, "pointers are reserved for optional access"),
    "insert_component": ("""
        #include <ecs/world.hh>
        struct PointerComponent {};
        int main() {
            ecs::world world;
            auto const entity = world.spawn();
            world.insert_component(entity, new PointerComponent{});
        }
    """, "pointers are reserved for optional access"),
    "emplace_component": ("""
        #include <ecs/world.hh>
        struct PointerComponent {};
        int main() {
            ecs::world world;
            auto const entity = world.spawn();
            world.emplace_component<PointerComponent*>(entity, new PointerComponent{});
        }
    """, "pointers are reserved for optional access"),
    "rvalue_reference_system_parameter": ("""
        #include <ecs/world.hh>
        struct Position {};
        int main() {
            ecs::world world;
            world.for_each([](Position&&) {});
        }
    """, "take components by lvalue reference or by copyable value"),
    "noncopyable_value_system_parameter": ("""
        #include <ecs/world.hh>
        struct MoveOnly {
            MoveOnly() = default;
            MoveOnly(MoveOnly const&) = delete;
            MoveOnly(MoveOnly&&) = default;
        };
        int main() {
            ecs::world world;
            world.for_each([](MoveOnly) {});
        }
    """, "take components by lvalue reference or by copyable value"),
    "mutable_world_system_parameter": ("""
        #include <ecs/world.hh>
        int main() {
            ecs::world world;
            world.for_each([](ecs::world&) {});
        }
    """, "systems cannot mutate the world"),
}

for name, (source, expected_error) in cases.items():
    with tempfile.TemporaryDirectory() as temp_dir:
        source_path = pathlib.Path(temp_dir) / "compile_fail.cpp"
        source_path.write_text(source)

        command = [args.compiler]
        command.extend(shlex.split(args.compiler_arg1))
        command.extend(shlex.split(args.cxx_flags))
        command.extend(shlex.split(args.config_cxx_flags))

        if args.frontend == "MSVC":
            standard = "latest" if args.standard == "23" else args.standard
            command.extend([
                "/nologo",
                f"/std:c++{standard}",
                f"/I{args.include_dir}",
                "/Zs",
            ])
        else:
            dialect = "gnu++" if args.extensions.upper() in ("1", "ON", "TRUE") else "c++"
            command.extend([
                f"-std={dialect}{args.standard}",
                "-I",
                args.include_dir,
                "-fsyntax-only",
            ])

        command.append(str(source_path))

        result = subprocess.run(command, capture_output=True, text=True, check=False)
        output = result.stdout + result.stderr
        if result.returncode == 0:
            raise SystemExit(f"{name}: invalid source unexpectedly compiled")
        if expected_error not in output:
            raise SystemExit(f"{name}: compilation failed for an unexpected reason:\n{output}")
