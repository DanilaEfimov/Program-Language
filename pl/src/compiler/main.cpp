#include "../../include/pl/compiler/derpy.hpp"

#include <iostream>
#include <sysexits.h>

int main(int argc, char* argv[]) {
    try {
        auto arguments = plc::cli::parse(argc, argv);

        if (!arguments.has_value())
            return 0;

        int exit_code = 0;

        for (std::size_t i = 0;
             i < arguments->input_files.size(); ++i) {

            plc::ProcessingOptions options = arguments->processing;

            options.input = arguments->input_files[i];
            options.id = static_cast<plc::fileid_t>(i);

            if (options.output.empty()) {
                options.output = options.input;
                options.output.replace_extension(".plb");
            }

            plc::Processing processing(options);

            const int status = processing.run();

            if (status != 0 && exit_code == 0)
                exit_code = status;
        }

        return exit_code;
    }
    catch (const std::exception& e) {
        std::cerr << "derpy: " << e.what() << '\n';
        return EX_USAGE;
    }
}
