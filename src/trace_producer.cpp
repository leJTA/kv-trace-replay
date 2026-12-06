#include "trace_producer.hpp"

#include "trace_error.hpp"

namespace KV_trace {
	std::ostream& operator<<(std::ostream& os, Trace_format format)
	{
		switch (format) {
		case Trace_format::twitter:
			return os << "twitter";
		case Trace_format::oracle_general:
			return os << "oracleGeneral";
		}

		return os;
	}

	Trace_producer::Trace_producer(const std::string& trace_file, Trace_format format,
								   int64_t limit)
		: _trace_file{trace_file}, _format{format}, _request_buffer{nullptr}, _max_count{limit}
	{}

	std::error_code Trace_producer::start()
	{
		std::ifstream trace{_trace_file};
		if (!trace.is_open()) {
			return Trace_error::trace_file_open_failed;
		}

		switch (_format) {
		case Trace_format::twitter:
			_produce_from_twitter(trace);
			break;
		case Trace_format::oracle_general:
			_produce_from_oracle_general(trace);
			break;
		default:
			trace.close();
			return Trace_error::invalid_trace_format;
		}
		trace.close();

		return {};
	}

	void Trace_producer::_produce_from_twitter(std::ifstream& is) const
	{
		std::string line;
		int count = 0;
		while (std::getline(is, line) && (_max_count < 0 || count++ < _max_count)) {
			_request_buffer->push(Request::read_twitter_record(line));
		}
	}

	void Trace_producer::_produce_from_oracle_general(std::ifstream& is) const
	{
		Oracle_general_record record;
		int count = 0;
		while (!is.eof() && (_max_count < 0 || count++ < _max_count)) {
			is.read(reinterpret_cast<char*>(record.data()), record.size());
			_request_buffer->push(Request::read_oracle_general_record(record));
		}
	}
} // namespace KV_trace