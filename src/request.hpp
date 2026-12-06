#ifndef __REQUEST_HPP__
#define __REQUEST_HPP__

#include "bounded_queue.hpp"

namespace KV_trace {
	enum class Operation {
		op_get,
		op_set,
		op_delete,
		op_unsupported
	};

	struct Oracle_general_record {
		uint32_t timestamp;
		uint32_t obj_size;
		uint64_t obj_id;
		int64_t next_access_vtime; // -1 if no next access
	};

	constexpr uint8_t max_key_size = 128;

	struct Request {
		uint32_t timestamp;
		Operation operation;
		char key[max_key_size];
		uint32_t value_size;
		uint32_t ttl;
		uint8_t key_size;
		uint8_t client_id;

		static Request read_twitter_record(std::string_view record);
		static Request read_oracle_general_record(Oracle_general_record record);
	};

	using Request_buffer = Bounded_queue<Request>;
} // namespace KV_trace

#endif // __REQUEST_HPP__