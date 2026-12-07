#ifndef __CONFIG_HPP__
#define __CONFIG_HPP__

#include <string>

#include "sender_pool.hpp"
#include "request_producer.hpp"

namespace KV_trace {
	struct Config {
		void parse_command_line(int argc, const char* const argv[]);

		bool help = false;
		bool error = false;
		std::string error_msg;
		std::string help_msg;
		std::string trace_file;
		Trace_format trace_format;
		std::string data_file;
		bool ignore_timing = false;
		int64_t max_requests;
		std::string host;
		int port;
		KV_trace::Protocol protocol;
		int nthreads;
		size_t buffer_size;
		std::string output_csv;
		std::string output_cdf;
	};
} // namespace KV_trace

#endif // __CONFIG_HPP__