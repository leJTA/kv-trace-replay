#ifndef __REQUEST_PRODUCER_HPP__
#define __REQUEST_PRODUCER_HPP__

#include <fstream>
#include <string>

#include "request.hpp"
#include "system_error"

namespace KV_trace {
	class Request_producer {
	public:
		explicit Request_producer(const std::string& trace_file, Trace_format format,
								  int64_t limit);
		inline void attach_request_buffer(Request_buffer& request_buffer)
		{
			_request_buffer = &request_buffer;
		}
		std::error_code start();

	private:
		void _produce_from_twitter(std::ifstream& is) const;
		void _produce_from_oracle_general(std::ifstream& is) const;

		std::string _trace_file;
		Trace_format _format;
		Request_buffer* _request_buffer;
		const int64_t _max_count;
	};
} // namespace KV_trace

#endif // __REQUEST_PRODUCER_HPP__