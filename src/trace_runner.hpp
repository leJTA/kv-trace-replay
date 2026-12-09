#ifndef __TRACE_PLAYER_HPP__
#define __TRACE_PLAYER_HPP__

#include <fstream>
#include <memory>
#include <print>
#include <string_view>

#include "config.hpp"
#include "data_source.hpp"
#include "request.hpp"
#include "request_producer.hpp"
#include "sender_pool.hpp"
#include "trace_error.hpp"

static constexpr size_t _max_data_size = 256 * 1024; // 256 KB

namespace KV_trace {
	class Trace_runner {
	public:
		explicit Trace_runner(const Config& config)
			: _data_file{config.data_file}, _data_source{_max_data_size},
			  _request_buffer{config.buffer_size},
			  _request_producer{config.trace_file, config.trace_format, config.max_requests},
			  _sender_pool{config.nthreads, config.host, config.port, config.protocol,
						   config.ignore_timing},
			  _output_csv{config.output_csv}, _output_cdf{config.output_cdf}
		{}

		std::error_code run()
		{
			std::error_code ec;
			ec = _data_source.load(_data_file);
			if (ec) {
				return ec;
			}

			_request_producer.attach_request_buffer(_request_buffer);
			_sender_pool.set_data_source(&_data_source);
			_sender_pool.attach_request_buffer(&_request_buffer);
			_sender_pool.start();

			ec = _request_producer.start();
			if (ec) {
				_request_buffer.close();
				return ec;
			}

			// close the queue to notify clients so that they do not get stuck waiting for new
			// requests
			_request_buffer.close();
			_sender_pool.wait();

			if (!_output_csv.empty()) {
				std::ofstream csv{_output_csv, std::ios::app};
				if (!csv.is_open()) {
					return Trace_error::csv_file_open_failed;
				}
				std::println(csv, "requests,time,min,max,mean,median,p90,p95,p99,p99.9");
				std::println(
					csv, "{},{},{},{},{},{},{},{},{},{}", _sender_pool.statistics()->total_count(),
					_sender_pool.statistics()->total_time(), _sender_pool.statistics()->min(),
					_sender_pool.statistics()->max(), _sender_pool.statistics()->mean(),
					_sender_pool.statistics()->percentile(50),
					_sender_pool.statistics()->percentile(90),
					_sender_pool.statistics()->percentile(95),
					_sender_pool.statistics()->percentile(99),
					_sender_pool.statistics()->percentile(99.9));
			}

			if (!_output_cdf.empty()) {
				std::ofstream file{_output_cdf, std::ios::trunc};
				if (!file.is_open()) {
					return Trace_error::cdf_file_open_failed;
				}
				std::vector<std::pair<double, double>> cdf = _sender_pool.statistics()->cdf();
				for (const auto& val : cdf) {
					std::println(file, "{:.1f},{:.3f}", val.first, val.second);
				}
			}

			return {};
		}

		Statistics* statistics() const { return _sender_pool.statistics(); }

	private:
		std::string _data_file;
		Data_source _data_source;
		Request_buffer _request_buffer;
		Request_producer _request_producer;
		Sender_pool _sender_pool;
		std::string _output_csv;
		std::string _output_cdf;
	};
} // namespace KV_trace

#endif // __TRACE_PLAYER_HPP__