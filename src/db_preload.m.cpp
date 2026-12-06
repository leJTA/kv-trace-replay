#include <iostream>
#include <print>
#include <string>
#include <system_error>
#include <unordered_set>

#include <boost/program_options.hpp>
#include <rocksdb/db.h>
#include <rocksdb/options.h>

#include "data_source.hpp"
#include "request.hpp"

constexpr size_t max_value_size = 256 * 1024; // 256 KB
constexpr size_t default_size = 1 * 1024; // 1KB

namespace KV_trace {
	struct Config {
		std::vector<std::string> data_files;
		std::string trace_file;
		Trace_format trace_format;
		std::string db_path;
		uint threads;
		int64_t max_requests;
		int64_t value_size;
		bool verbose;
		bool dry_run;
	};

	Config parse_command_line(int argc, const char* const argv[])
	{
		namespace po = boost::program_options;
		Config config;
		po::options_description desc{"Command line options"};

		// clang-format off
        desc.add_options()
            ("help,h","print this help message")
            ("data-files,d", po::value(&config.data_files)->required()->multitoken(),
                "data source files (round-robin iteration)")
            ("trace-file,f", po::value(&config.trace_file)->required(), "trace file")
			("format", po::value(&config.trace_format)->default_value(Trace_format::twitter),
				"trace format: twitter or oracleGeneral")
            ("db-path,b", po::value(&config.db_path)->required(),
                "RocksDB database path")
			("threads,t", po::value(&config.threads)->default_value(4),
            	"number of writer threads")
			("max-requests,N", po::value(&config.max_requests)->default_value(-1),
				"maximum number of trace requests to process (-1 for all requests)")
			("value-size,S", po::value(&config.value_size)->default_value(-1),
				"use a fixed value size in bytes for all objects (-1 to use sizes from trace)")
			("dry-run,n", po::bool_switch(&config.dry_run),
				"perform a trial run without writing to the database")
			("verbose,v", po::bool_switch(&config.verbose), "print requests while preloading");
		// clang-format on

		try {
			po::variables_map vm;
			po::store(po::parse_command_line(argc, argv, desc), vm);

			if (vm.count("help")) {
				std::cout << desc;
				std::exit(EXIT_SUCCESS);
			}

			po::notify(vm);
		}
		catch (const po::error& e) {
			std::println("Error: {}", e.what());
			std::exit(EXIT_FAILURE);
		}

		return config;
	}
} // namespace KV_trace

int main(int argc, char* argv[])
{
	const auto config = KV_trace::parse_command_line(argc, argv);

	std::println();
	std::print("Data files:");
	std::for_each(config.data_files.begin(), config.data_files.end(),
				  [](const std::string& s) { std::print(" {}", s); });
	std::println();
	std::println("Trace file: {}", config.trace_file);
	std::println("DB path   : {}", config.db_path);
	std::println("Dry run   : {}", config.dry_run ? "yes" : "no");
	std::println();

	std::ifstream trace{config.trace_file};
	if (!trace) {
		std::println(stderr, "Failed to open trace file: {}", config.trace_file);
		return EXIT_FAILURE;
	}

	// Load the data files
	std::vector<KV_trace::Data_source> data_sources{};
	for (const std::string& dfile : config.data_files) {
		KV_trace::Data_source dsource{max_value_size};
		if (const auto ec = dsource.load(dfile)) {
			std::println("{}", ec.message());
			return EXIT_FAILURE;
		}
		data_sources.push_back(std::move(dsource));
	}

	// Open RocksDB
	rocksdb::Options options;
	options.enable_pipelined_write = true;
	options.IncreaseParallelism(config.threads);
	options.compression = rocksdb::kNoCompression;
	options.create_if_missing = true;
	rocksdb::DB* db = nullptr;

	auto status = rocksdb::DB::Open(options, config.db_path, &db);
	if (!status.ok()) {
		std::println("Failed to open RocksDB: {}", status.ToString());
		return EXIT_FAILURE;
	}

	std::unordered_set<std::string> key_set;
	std::string key;
	int64_t count = 0;
	KV_trace::Request request;
	std::uint64_t inserted = 0;
	std::uint64_t total_size = 0;
	int source_count = data_sources.size();
	int source_id = 0;

	while (!trace.eof() && (config.max_requests < 0 || count++ < config.max_requests)) {
		if (config.trace_format == KV_trace::Trace_format::twitter) {
			std::string record;
			std::getline(trace, record);
			request = KV_trace::Request::read_twitter_record(record);
		}
		else if (config.trace_format == KV_trace::Trace_format::oracle_general) {
			KV_trace::Oracle_general_record record;
			trace.read(reinterpret_cast<char*>(record.data()), record.size());
			request = KV_trace::Request::read_oracle_general_record(record);
		}
		else {
			std::println(stderr, "Format error");
			return EXIT_FAILURE;
		}

		if (request.operation != KV_trace::Operation::op_get || key_set.contains(request.key))
			continue;

		if (config.value_size > 0) {
			request.value_size = config.value_size;
		}
		else if (request.value_size == 0) {
			request.value_size = default_size;
		}

		key.assign(request.key, request.key_size);
		key_set.insert(key);
		const rocksdb::Slice value{data_sources[source_id].data(), request.value_size};

		if (!config.dry_run) {
			status = db->Put(rocksdb::WriteOptions{}, key, value);
			if (!status.ok()) {
				std::println("Failed to insert key '{}': {}", key, status.ToString());
				delete db;
				return EXIT_FAILURE;
			}
		}

		if (config.verbose) {
			std::println("key = '{}' size = {}", key, request.value_size);
		}

		if (++source_id == source_count)
			source_id = 0; // round-robin incrementation

		++inserted;
		total_size += request.value_size;
		key.clear();
	}

	std::println();
	std::println("---------------------------------");
	std::println("Preload completed");
	std::println("---------------------------------");
	std::println("Maximum value size: {:.2f} KB", max_value_size / 1024.0);
	std::println("Total value size  : {:.2f} MB", total_size / (1024.0 * 1024.0));
	std::println("Inserted values   : {}", inserted);

	if (!config.dry_run) {
		uint64_t estimated_live_size = 0;
		uint64_t estimated_num_keys = 0;
		db->GetIntProperty(rocksdb::DB::Properties::kEstimateNumKeys, &estimated_num_keys);
		db->GetIntProperty(rocksdb::DB::Properties::kEstimateLiveDataSize, &estimated_live_size);

		std::println("RocksDB estimated number of keys: {}", estimated_num_keys);
		std::println("RocksDB live data   : {:.2f} MB", estimated_live_size / (1024.0 * 1024.0));
	}

	delete db;
	return EXIT_SUCCESS;
}
