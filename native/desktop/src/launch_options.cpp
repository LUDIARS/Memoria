// Domain: plugin-framework
#include "launch_options.hpp"

namespace memoria::desktop {

LaunchOptions read_launch_options(const std::vector<std::string>& arguments) {
	LaunchOptions options;
	for (const std::string& argument : arguments) {
		if (argument == kHiddenFlag) options.is_hidden = true;
		if (argument == "--devtools") options.has_devtools = true;
		if (argument == "--smoke") options.is_smoke = true;
	}
	return options;
}

}
