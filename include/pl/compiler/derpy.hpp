
#pragma once

#include "pipeline/processing.hpp"
#include "helper.hpp"
#include "parser/args.hpp"

#include <boost/program_options.hpp>

#include <algorithm>
#include <charconv>
#include <cctype>
#include <cstdint>
#include <filesystem>
#include <iostream>
#include <limits>
#include <optional>
#include <set>
#include <stdexcept>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>

#define DERPY_VERSION "1.0.0"

namespace plc::cli {

namespace po = boost::program_options;
namespace fs = std::filesystem;

struct Arguments {
    plc::ProcessingOptions processing{};
    std::vector<fs::path> input_files;
};

inline Phase parse_phase(const std::string& value) {
    if (value == "preprocessing")
        return Phase::Preprocessing;

    if (value == "tokenizing")
        return Phase::Tokenizing;

    if (value == "parsing")
        return Phase::Parsing;

    if (value == "assembling")
        return Phase::Assembling;

    throw std::invalid_argument("unknown compilation phase: " + value);
}

inline Phase parse_dump_phase(const std::string& value) {
    Phase phase = parse_phase(value);

    if (phase == Phase::Assembling)
        throw std::invalid_argument(
            "assembling cannot be dumped as an intermediate phase"
        );

    return phase;
}

inline std::string trim(std::string value) {
    const auto first = value.find_first_not_of(" \t");

    if (first == std::string::npos)
        return {};

    const auto last = value.find_last_not_of(" \t");

    return value.substr(first, last - first + 1);
}

inline void parse_dump_list(
    const std::string& value,
    std::set<Phase>& result
) {
    std::size_t begin = 0;

    while (begin <= value.size()) {
        const auto end = value.find(',', begin);

        std::string phase = trim(value.substr(
            begin,
            end == std::string::npos
                ? std::string::npos
                : end - begin
        ));

        if (phase.empty())
            throw std::invalid_argument("empty phase in --dump");

        result.insert(parse_dump_phase(phase));

        if (end == std::string::npos)
            break;

        begin = end + 1;
    }
}

// Supported values:
//   123       decimal
//   0d123     decimal
//   0x7B      hexadecimal
//   0b1111011 binary

inline plabi::value_t parse_define_value(
    std::string_view value
) {
    int base = 10;

    if (value.starts_with("0x")) {
        base = 16;
        value.remove_prefix(2);
    }
    else if (value.starts_with("0b")) {
        base = 2;
        value.remove_prefix(2);
    }
    else if (value.starts_with("0d")) {
        base = 10;
        value.remove_prefix(2);
    }

    if (value.empty())
        throw std::invalid_argument("empty --define value");

    plabi::address_t result{};

    const auto [ptr, ec] = std::from_chars(
        value.data(),
        value.data() + value.size(),
        result,
        base
    );

    if (ec != std::errc{} || ptr != value.data() + value.size()) {
        throw std::invalid_argument(
            "invalid numeric value in --define"
        );
    }

    return result;
}

inline std::pair<std::string, plabi::address_t>
parse_definition(const std::string& definition) {
    const auto separator = definition.find('=');

    if (separator == std::string::npos || separator == 0) {
        throw std::invalid_argument(
            "expected --define=NAME=VALUE"
        );
    }

    std::string name = definition.substr(0, separator);
    std::string_view value(definition.data() + separator + 1,
                           definition.size() - separator - 1);

    // Match the current tokenizer's identifier character set.
    if (!std::all_of(name.begin(), name.end(),
                     [](char c) {
                         return TokenRecognizer::is_ident_char(c);
                     })) {
        throw std::invalid_argument(
            "invalid identifier in --define: " + name
        );
    }

    return {name, parse_define_value(value)};
}

inline fs::path default_output_path(const fs::path& input) {
    fs::path output = input;
    output.replace_extension(".bytecode");
    return output;
}

inline std::optional<Arguments> parse(
    int argc,
    char* argv[],
    std::ostream& output = std::cout
) {
    po::options_description desc("Derpy · compiler CLI");

    desc.add_options()

        ("help,h",
            "show this help message")

        ("version",
            "show compiler version")

        ("input",
            po::value<std::vector<std::string>>(),
            "input source files")

        ("output,o",
            po::value<std::string>(),
            "output bytecode file (single input only)")

        // Pipeline

        ("preprocess-only,E",
            "run preprocessing only")

        ("stop-after",
            po::value<std::string>(),
            "stop after preprocessing, tokenizing, parsing or assembling")

        // Dumps

        ("dump",
            po::value<std::string>(),
            "dump selected phases: preprocessing,tokenizing,parsing")

        ("save-temps",
            "save all intermediate files")

        ("dump-dir",
            po::value<std::string>()->default_value("."),
            "directory for intermediate files")

        // Symbol table

        ("define",
            po::value<std::vector<std::string>>()->composing(),
            "predefine symbol: NAME=VALUE (repeatable)")

        ("overwrite",
            po::value<std::string>()->default_value("allow"),
            "symbol redefinition policy: allow or error")

        ("ignore-case",
            "make identifiers case-insensitive")

        ("max-identifier-length",
            po::value<unsigned int>()->default_value(255),
            "maximum identifier length (1..255)")

        // Diagnostics

        ("verbose",
            "show additional compiler information")

        ("quiet,q",
            "suppress informational output");

    // Positional arguments

    po::positional_options_description positional;
    positional.add("input", -1);

    po::variables_map vm;

    po::store(
        po::command_line_parser(argc, argv)
            .options(desc)
            .positional(positional)
            .run(),
        vm
    );

    po::notify(vm);

    if (vm.count("version")) {
#ifdef DERPY_VERSION
        output << "Derpy " << DERPY_VERSION << '\n';
#else
        output << "Derpy (development build)\n";
#endif
    }

    if (vm.count("help")) {
        output
            << "Usage: derpy [options] <input-files...>\n\n"
            << desc << '\n';
    }

    if (vm.count("help") || vm.count("version"))
        return std::nullopt;

    Arguments result;

    auto& options = result.processing;

    if (!vm.count("input")) {
        throw std::invalid_argument(
            "no input files specified"
        );
    }

    for (const auto& file : vm["input"].as<std::vector<std::string>>())
        result.input_files.emplace_back(file);

    // fileid_t is uint16_t.
    if (result.input_files.size() >
        static_cast<std::size_t>(
            std::numeric_limits<fileid_t>::max()
        ) + 1) {
        throw std::invalid_argument(
            "too many input files"
        );
    }

    if (vm.count("output")) {
        if (result.input_files.size() != 1) {
            throw std::invalid_argument(
                "-o can only be used with a single input file"
            );
        }

        options.output = vm["output"].as<std::string>();
    }
    else if (result.input_files.size() == 1) {
        options.output = default_output_path(
            result.input_files.front()
        );
    }

    // With multiple files and no -o, output is resolved
    // separately for each input by the caller.

    // Preserve compatibility with the current Processing API.
    if (result.input_files.size() == 1) {
        options.input = result.input_files.front();
        options.id = 0;
    }

    if (vm.count("stop-after")) {
        options.stop_after = parse_phase(
            vm["stop-after"].as<std::string>()
        );
    }

    if (vm.count("preprocess-only")) {
        if (options.stop_after.has_value() &&
            options.stop_after.value() != Phase::Preprocessing) {
            throw std::invalid_argument(
                "-E conflicts with --stop-after"
            );
        }

        options.stop_after = Phase::Preprocessing;
    }

    options.dump_directory = vm["dump-dir"].as<std::string>();

    if (vm.count("dump")) {
        parse_dump_list(
            vm["dump"].as<std::string>(),
            options.to_dump
        );
    }

    if (vm.count("save-temps")) {
        options.keep_intermediates = true;

        options.to_dump.insert(Phase::Preprocessing);
        options.to_dump.insert(Phase::Tokenizing);
        options.to_dump.insert(Phase::Parsing);
    }

    const std::string overwrite =
        vm["overwrite"].as<std::string>();

    if (overwrite == "allow") {
        options.symbols_options.overwrite_policy =
            plp::OverwritePolicy::Overwrite;
    }
    else if (overwrite == "error") {
        options.symbols_options.overwrite_policy =
            plp::OverwritePolicy::Error;
    }
    else {
        throw std::invalid_argument(
            "--overwrite must be allow or error"
        );
    }

    const bool ignore_case = vm.count("ignore-case") != 0;

    if (ignore_case)
        options.symbols_options.case_sensitive = false;

    const auto max_length =
        vm["max-identifier-length"].as<unsigned int>();

    if (max_length == 0 ||
        max_length > std::numeric_limits<std::uint8_t>::max()) {
        throw std::invalid_argument(
            "--max-identifier-length must be between 1 and 255"
        );
    }

    options.symbols_options.max_identifier_length =
        static_cast<std::uint8_t>(max_length);

    if (vm.count("define")) {
        for (const auto& definition :
             vm["define"].as<std::vector<std::string>>()) {

            auto [name, value] = parse_definition(definition);

            // Match SymbolTable's case-insensitive resolution.
            if (ignore_case) {
                std::transform(
                    name.begin(), name.end(), name.begin(),
                    [](unsigned char c) {
                        return static_cast<char>(std::tolower(c));
                    }
                );
            }

            options.symbols_options.predefined.insert_or_assign(
                std::move(name), value
            );
        }
    }

    options.inspection_config = plp::InspectorConfig{plp::InspectionLevel::All};
    //= vm.count("quiet") != 0;
    if(vm.count("quite") != 0) 
      options.inspection_config.level = plp::InspectionLevel::None;

    // --quiet takes precedence over --verbose.
    if(vm.count("verbose") != 0 && vm.count("quite") == 0)
      options.inspection_config.level = plp::InspectionLevel::Verbose;

    return result;
}

} // namespace plc::cli
