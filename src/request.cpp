#include "request.hpp"

#include <charconv>
#include <cstring>
#include <iostream>
#include <ranges>
#include <string_view>
#include <vector>

namespace KV_trace {
	static Operation _op_from_str(std::string_view op)
	{
		if (op == "get") {
			return Operation::op_get;
		}
		else if (op == "set") {
			return Operation::op_set;
		}
		else if (op == "deleted") {
			return Operation::op_delete;
		}
		else {
			return Operation::op_unsupported;
		}
	}

	std::ostream& operator<<(std::ostream& os, const Trace_format& format)
	{
		switch (format) {
		case Trace_format::twitter:
			return os << "twitter";
		case Trace_format::oracle_general:
			return os << "oracleGeneral";
		}

		return os;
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

	Request Request::read_twitter_record(std::string_view record)
	{
		std::vector<std::string> fields =
			record | std::views::split(',') | std::ranges::to<std::vector<std::string>>();

		// Twitter Twemcache format
		// - fields[0] timestamp in sec
		// - fields[1] anonymized key
		// - fields[2] key size in bytes
		// - fields[3] value size in bytes
		// - fields[4] client id
		// - fields[5] operation: one of
		// get/gets/set/add/replace/cas/append/prepend/delete/incr/decr
		// - fields[6] TTL (time-to-live)

		Request req;

		std::from_chars(fields[0].data(), fields[0].data() + fields[0].size(), req.timestamp);
		strcpy(req.key, fields[1].c_str());
		std::from_chars(fields[2].data(), fields[2].data() + fields[2].size(), req.key_size);
		std::from_chars(fields[3].data(), fields[3].data() + fields[3].size(), req.value_size);
		std::from_chars(fields[4].data(), fields[4].data() + fields[4].size(), req.client_id);
		req.operation = _op_from_str(fields[5].c_str());
		std::from_chars(fields[6].data(), fields[6].data() + fields[6].size(), req.ttl);

		return req;
	}

	Request Request::read_oracle_general_record(Oracle_general_record record)
	{
		Request req;

		// Oracle General Format
		// - uint32_t clock_time;
		// - uint64_t obj_id;
		// - uint32_t obj_size;
		// - int64_t next_access_vtime;  // -1 if no next access

		uint64_t obj_id;

		std::memcpy(&req.timestamp, record.data(), 4);
		std::memcpy(&obj_id, record.data() + 4, 8);
		std::to_chars(req.key, req.key + max_key_size, obj_id);
		req.operation = Operation::op_get;
		std::memcpy(&req.value_size, record.data() + 12, 4);
		// ignore next_access_vtime
		req.key_size = strlen(req.key);
		req.ttl = 0;

		return req;
	}
} // namespace KV_trace