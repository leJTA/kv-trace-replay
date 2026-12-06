#include "config.hpp"

#include <boost/program_options.hpp>
#include <iostream>

namespace KV_trace {
	std::istream& operator>>(std::istream& is, Protocol& protocol)
	{
		std::string token;
		is >> token;

		if (token == "http")
			protocol = Protocol::http;
		else if (token == "tcp")
			protocol = Protocol::tcp;
		else if (token == "console")
			protocol = Protocol::console;
		else
			is.setstate(std::ios_base::failbit);

		return is;
	}

	std::istream& operator>>(std::istream& is, Trace_format& format)
	{
		std::string token;
		is >> token;

		if (token == "twitter")
			format = Trace_format::twitter;
		else if (token == "oracleGeneral")
			format = Trace_format::oracle_general;
		else
			is.setstate(std::ios_base::failbit);

		return is;
	}

	void Config::parse_command_line(int argc, const char* const argv[])
	{
		namespace po = boost::program_options;
		try {
			po::options_description desc{"Command line options"};
			// clang-format off
			desc.add_options()
				("help", "print this help message")
				("trace-file,f", po::value(&trace_file)->required(), "trace file")
				("format", po::value(&trace_format)->default_value(Trace_format::twitter),
					"trace format: twitter or oracleGeneral")
				("data-file,d", po::value(&data_file)->required(), "data source file")
				("host,h", po::value(&host)->default_value("localhost"), "host address")
				("port,p", po::value(&port)->default_value(9000), "host port")
				("protocol,x", po::value(&protocol)->default_value(Protocol::http),
					"request protocol: http, tcp or console")
				("ignore-timing,i", po::bool_switch(&ignore_timing),
					"replay trace requests without respecting their timestamps")
				("max-requests,N", po::value(&max_requests)->default_value(-1), 
					"maximum number of trace requests to replay (-1 -1 to replay all requests)")
				("threads,t", po::value(&nthreads)->default_value(4), "number of sender threads")
				("buffer-size,b", po::value(&buffer_size)->default_value(4096), 
					"size of the request buffer")
				("output-csv,o", po::value<std::string>(), 
					"export the statistics to the given csv file")
				("cdf", po::value<std::string>(), "export the CDF to the given file")
			;
			// clang-format on
			po::variables_map vm;
			po::store(po::parse_command_line(argc, argv, desc), vm);

			if (vm.count("help")) {
				help = true;
				std::stringstream ss;
				ss << desc;
				help_msg = std::move(ss).str();
				return;
			}

			po::notify(vm);

			if (vm.count("output-csv")) {
				output_csv = vm["output-csv"].as<std::string>();
			}
			if (vm.count("cdf")) {
				output_cdf = vm["cdf"].as<std::string>();
			}
		}
		catch (std::exception& e) {
			error = true;
			error_msg = e.what();
		}
	}
} // namespace KV_trace
