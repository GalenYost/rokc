#define NOB_IMPLEMENTATION
#include "nob.h"

#include "config.h"

int starts_with(const char *str, const char *prefix) {
    size_t prefix_len = strlen(prefix);
    return strncmp(str, prefix, prefix_len) == 0;
}

int ends_with(const char *str, const char *suffix) {
    size_t str_len = strlen(str);
    size_t suffix_len = strlen(suffix);
    if (str_len < suffix_len) return 0;
    return strcmp(str + str_len - suffix_len, suffix) == 0;
}

void collect_sources_excluding(Nob_Cmd *cmd, const char *dir_path, const char *exclude_path) {
    Nob_File_Paths children = {0};
    if (!nob_read_entire_dir(dir_path, &children)) return;

    for (size_t i = 0; i < children.count; ++i) {
        const char *name = children.items[i];
        if (strcmp(name, ".") == 0) continue;
        if (strcmp(name, "..") == 0) continue;

        const char *path = nob_temp_sprintf("%s/%s", dir_path, name);
        if (exclude_path && strcmp(path, exclude_path) == 0) continue;

        if (nob_get_file_type(path) == NOB_FILE_DIRECTORY) {
            collect_sources_excluding(cmd, path, exclude_path);
        } else {
            if (ends_with(name, ".c")) {
                nob_cmd_append(cmd, path);
            }
        }
    }
}

void collect_sources(Nob_Cmd *cmd, const char *dir_path) {
    collect_sources_excluding(cmd, dir_path, NULL);
}

typedef struct {
    const char *name;
    const char *signature;
    const char *description;
} Command;

typedef struct {
    Command *items;
    size_t count;
    size_t capacity;
    bool picked;
} Commands;

bool command(const char *arg, Commands *commands, const char *name, const char *signature, const char *description) {
    if (commands->picked) return false;
    
    Command cmd = { .name = name, .signature = signature, .description = description };
    nob_da_append(commands, cmd);
    
    if (strcmp(arg, name) == 0) {
        commands->picked = true;
        return true;
    }
    return false;
}

void print_help(Commands commands) {
    nob_log(INFO, "Usage: ./nob <command>");
    nob_log(INFO, "Commands:");
    for (size_t i = 0; i < commands.count; ++i) {
        nob_log(INFO, "    %-10s %-15s - %s", 
            commands.items[i].name, 
            commands.items[i].signature, 
            commands.items[i].description);
    }
}

bool build_compiler() {
    nob_log(INFO, "--- Building %s Compiler ---", COMPILER_NAME);
    
    if (!nob_mkdir_if_not_exists(BUILD_FOLDER)) return false;

    Nob_Cmd cmd = {0};

    nob_cmd_append(&cmd, "cc");
    nob_cmd_append(&cmd, "-Wall", "-Wextra", "-O3", "-g", "-I.");
    nob_cmd_append(&cmd, "-o", nob_temp_sprintf("%s/%s", BUILD_FOLDER, EXEC_NAME));

    collect_sources(&cmd, "src");
    
    return nob_cmd_run(&cmd);
}

bool run_compiler(int argc, char **argv) {
    Nob_Cmd cmd = {0};
    nob_cmd_append(&cmd, nob_temp_sprintf("%s/%s", BUILD_FOLDER, EXEC_NAME));
    
    for (int i = 0; i < argc; ++i) nob_cmd_append(&cmd, argv[i]);
    
    return nob_cmd_run(&cmd);
}

bool run_clear() {
    nob_log(INFO, "Running clear");
    
    Nob_Cmd cmd = {0};

    nob_cmd_append(&cmd, "rm", "-rf");
    nob_cmd_append(&cmd, BUILD_FOLDER);
    nob_cmd_append(&cmd, LOG_FILE_PATH);

    return nob_cmd_run(&cmd);
}

bool run_tests() {
    nob_log(INFO, "--- Running %s Test Suite ---", COMPILER_NAME);

    if (!nob_mkdir_if_not_exists(BUILD_FOLDER)) return false;

    Nob_File_Paths entries = {0};
    if (!nob_read_entire_dir("tests", &entries)) {
        nob_log(ERROR, "Could not read tests/ directory");
        return false;
    }

    size_t ran = 0;
    size_t failed = 0;

    for (size_t i = 0; i < entries.count; ++i) {
        const char *name = entries.items[i];
        if (!starts_with(name, "test_") || !ends_with(name, ".c")) continue;

        size_t stem_len = strlen(name) - 2;
        const char *src_path = nob_temp_sprintf("tests/%s", name);
        const char *bin_path = nob_temp_sprintf("%s/%.*s", BUILD_FOLDER, (int)stem_len, name);

        Nob_Cmd build_cmd = {0};
        nob_cmd_append(&build_cmd, "cc", "-Wall", "-Wextra", "-O0", "-g", "-I.");
        nob_cmd_append(&build_cmd, "-o", bin_path, src_path);
        collect_sources_excluding(&build_cmd, "src", "src/main.c");

        if (!nob_cmd_run(&build_cmd)) {
            nob_log(ERROR, "Failed to build test: %s", src_path);
            failed++;
            ran++;
            continue;
        }

        Nob_Cmd run_cmd = {0};
        nob_cmd_append(&run_cmd, bin_path);
        if (!nob_cmd_run(&run_cmd)) {
            nob_log(ERROR, "Test failed: %s", src_path);
            failed++;
        }
        ran++;
    }

    if (ran == 0) {
        nob_log(ERROR, "No test_*.c files found in tests/");
        return false;
    }

    nob_log(INFO, "Test suites: %zu passed, %zu failed", ran - failed, failed);
    return failed == 0;
}

int main(int argc, char **argv) {
    NOB_GO_REBUILD_URSELF(argc, argv);

    const char *program = nob_shift_args(&argc, &argv);
    const char *subcmd = (argc > 0) ? nob_shift_args(&argc, &argv) : "help";

    Commands commands = {0};

    if (command(
        subcmd,
        &commands,
        "build", "",
        nob_temp_sprintf("Compile the %s compiler", COMPILER_NAME))
    )
    {
        if (!build_compiler()) return 1;
        return 0;
    }

    if (command(subcmd, &commands, "run", "[args...]", "Build and run the compiler")) {
        if (!build_compiler()) return 1;
        if (!run_compiler(argc, argv)) return 1;
        return 0;
    }

    if (command(subcmd, &commands, "clear", "", "Clear previous build")) {
        if (!run_clear()) return 1;
        return 0;
    }
    
    if (command(subcmd, &commands, "test", "", "Run test suite")) {
        if (!run_tests()) return 1;
        return 0;
    }

    if (command(subcmd, &commands, "help", "", "Print this message")) {
        print_help(commands);
        return 0;
    }

    print_help(commands);
    nob_log(ERROR, "Unknown command: %s", subcmd);
    return 1;
}
