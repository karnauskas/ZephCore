"""Exercise the production generator through real incremental CMake builds."""
import os
from pathlib import Path
import subprocess
import tempfile
import unittest

MODULE = Path(__file__).resolve().parents[1] / "zephcore/cmake/build_revision.cmake"


class BuildRevisionTest(unittest.TestCase):
    def test_incremental_revision(self):
        with tempfile.TemporaryDirectory(prefix="zephcore-version-") as temporary:
            directory = Path(temporary)
            source, build = directory / "source", directory / "build"
            source.mkdir()
            env = os.environ.copy()
            # Do not inherit a caller's repository/worktree or signing configuration.
            for key in list(env):
                if key.startswith("GIT_"):
                    del env[key]
            env.update(GIT_CONFIG_NOSYSTEM="1", GIT_CONFIG_GLOBAL=os.devnull,
                       GIT_AUTHOR_NAME="Test", GIT_AUTHOR_EMAIL="test@example.invalid",
                       GIT_COMMITTER_NAME="Test", GIT_COMMITTER_EMAIL="test@example.invalid")

            def run(*args, cwd=source):
                return subprocess.check_output(args, cwd=cwd, env=env, text=True,
                                               stderr=subprocess.STDOUT).strip()

            (source / "CMakeLists.txt").write_text(
                'cmake_minimum_required(VERSION 3.20)\nproject(revision_test C)\n'
                'add_executable(app main.c)\n'
                'target_compile_definitions(app PRIVATE FIRMWARE_VERSION="1.18.2-zephcore")\n'
                f'include("{MODULE.as_posix()}")\n'
                'zephcore_add_build_revision(app "${CMAKE_CURRENT_SOURCE_DIR}" "${CMAKE_CURRENT_BINARY_DIR}")\n')
            (source / "main.c").write_text(
                '#include <stdio.h>\nconst char *zephcore_build_revision(void);\n'
                'const char *zephcore_firmware_version(void);\nconst char *zephcore_client_version(void);\n'
                'int main(void) { puts(zephcore_build_revision()); puts(zephcore_firmware_version());'
                ' puts(zephcore_client_version()); return 0; }\n')
            (source / ".gitignore").write_text('ignored\n')
            run("git", "init", "-q")
            run("git", "add", ".")
            run("git", "-c", "commit.gpgsign=false", "commit", "-qm", "initial")
            commit = run("git", "rev-parse", "--short=8", "HEAD")
            run("cmake", "-S", str(source), "-B", str(build), "-G", "Ninja")
            executable = build / ("app.exe" if os.name == "nt" else "app")
            generated = build / "zephcore_build_revision.c"

            def check(expected):
                run("cmake", "--build", str(build))
                self.assertEqual(run(str(executable)),
                                 expected + "\n1.18.2-zephcore (" + expected + ")"
                                 "\nzephcoretomqtt/1.1/1.18.2-zephcore-" + expected)

            check(commit)
            stamp = generated.stat().st_mtime_ns
            binary_stamp = executable.stat().st_mtime_ns
            check(commit)
            self.assertEqual(generated.stat().st_mtime_ns, stamp)
            self.assertEqual(executable.stat().st_mtime_ns, binary_stamp)
            (source / "ignored").write_text("generated output")
            check(commit)
            (source / "untracked").write_text("new source")
            check(commit + "-dirty")
            (source / "untracked").unlink()
            check(commit)
            (source / "main.c").write_text((source / "main.c").read_text() + "\n/* edited */\n")
            check(commit + "-dirty")
            run("git", "add", "main.c")
            check(commit + "-dirty")
            run("git", "-c", "commit.gpgsign=false", "commit", "-qm", "next")
            check(run("git", "rev-parse", "--short=8", "HEAD"))
            (source / ".git").rename(source / "git-metadata")
            check("unknown")
            # An archive nested in another repository must not report its parent's revision.
            run("git", "init", "-q", str(directory))
            run("git", "-C", str(directory), "-c", "commit.gpgsign=false",
                "commit", "--allow-empty", "-qm", "parent")
            check("unknown")


if __name__ == "__main__":
    unittest.main()
