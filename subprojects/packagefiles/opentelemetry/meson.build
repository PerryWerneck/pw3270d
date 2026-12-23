# Meson overlay for opentelemetry-cpp.
# Mirrors the default CMake configuration in INSTALL.md:
#   cmake .. && cmake --build . --target all
# API (header-only), SDK, ostream exporters, and in-memory exporters.
# Optional exporters (OTLP gRPC/HTTP/FILE, Prometheus, Zipkin, Elasticsearch)
# stay off, matching the CMake defaults.

project(
  'opentelemetry',
  'cpp',
  version: '1.31.0',
  meson_version: '>=0.54.0',
  default_options: [
    'cpp_std=c++14',
    'warning_level=1',
    'werror=false',
  ]
)

cxx = meson.get_compiler('cpp')
host_system = host_machine.system()

otel_args = [
  '-DOPENTELEMETRY_ABI_VERSION_NO=1',
]
if cxx.get_id() in ['gcc', 'clang']
  otel_args += ['-Wno-error=deprecated-declarations']
endif

otel_deps = [dependency('threads')]

if host_system == 'darwin'
  otel_deps += dependency('appleframeworks', modules: 'CoreFoundation')
endif

# Some 32-bit platforms need libatomic for 64-bit std::atomic (CheckAtomic.cmake).
if host_system != 'windows'
  atomic_test = '''
    #include <atomic>
    #include <cstdint>
    std::atomic<uint64_t> x(0);
    int main() {
      uint64_t i = x.load(std::memory_order_relaxed);
      x.store(i + 1, std::memory_order_relaxed);
      x.fetch_add(1, std::memory_order_relaxed);
      uint64_t expected = 0;
      x.compare_exchange_strong(expected, 1, std::memory_order_relaxed);
      return static_cast<int>(x.load(std::memory_order_relaxed) == 0);
    }
  '''
  if not cxx.links(atomic_test, name: '64-bit std::atomic without libatomic')
    otel_deps += cxx.find_library('atomic')
  endif
endif

api_inc = include_directories('api/include')
sdk_inc = include_directories('sdk/include')
sdk_src_inc = include_directories('sdk')
ext_inc = include_directories('ext/include')
ostream_inc = include_directories('exporters/ostream/include')
memory_inc = include_directories('exporters/memory/include')

otel_priv_inc = [api_inc, sdk_inc, sdk_src_inc, ext_inc, ostream_inc, memory_inc]
otel_pub_inc = [api_inc, sdk_inc, ext_inc, ostream_inc, memory_inc]

opentelemetry_api_dep = declare_dependency(
  include_directories: api_inc,
  compile_args: otel_args,
  dependencies: otel_deps,
)

# sdk/src/common
common_src = files(
  'sdk/src/common/random.cc',
  'sdk/src/common/global_log_handler.cc',
  'sdk/src/common/env_variables.cc',
  'sdk/src/common/base64.cc',
  'sdk/src/common/disabled.cc',
  'sdk/src/common/empty_attributes.cc',
)
if host_system == 'windows'
  common_src += files('sdk/src/common/platform/fork_windows.cc')
else
  common_src += files('sdk/src/common/platform/fork_unix.cc')
endif

# sdk/src/version, resource, instrumentationscope
sdk_base_src = files(
  'sdk/src/version/version.cc',
  'sdk/src/resource/resource.cc',
  'sdk/src/resource/resource_detector.cc',
  'sdk/src/resource/detail/percent_decode.cc',
  'sdk/src/instrumentationscope/instrumentation_scope.cc',
)

# sdk/src/trace
trace_src = files(
  'sdk/src/trace/tracer_context.cc',
  'sdk/src/trace/tracer_context_factory.cc',
  'sdk/src/trace/tracer_provider.cc',
  'sdk/src/trace/tracer_provider_factory.cc',
  'sdk/src/trace/tracer.cc',
  'sdk/src/trace/span.cc',
  'sdk/src/trace/exporter.cc',
  'sdk/src/trace/provider.cc',
  'sdk/src/trace/batch_span_processor.cc',
  'sdk/src/trace/batch_span_processor_factory.cc',
  'sdk/src/trace/batch_span_processor_options.cc',
  'sdk/src/trace/simple_processor_factory.cc',
  'sdk/src/trace/span_data.cc',
  'sdk/src/trace/span_limits.cc',
  'sdk/src/trace/samplers/always_on_factory.cc',
  'sdk/src/trace/samplers/always_off_factory.cc',
  'sdk/src/trace/samplers/parent.cc',
  'sdk/src/trace/samplers/parent_factory.cc',
  'sdk/src/trace/samplers/probability.cc',
  'sdk/src/trace/samplers/probability_factory.cc',
  'sdk/src/trace/samplers/trace_id_ratio.cc',
  'sdk/src/trace/samplers/trace_id_ratio_factory.cc',
  'sdk/src/trace/samplers/ot_trace_state.cc',
  'sdk/src/trace/samplers/composite_sampler.cc',
  'sdk/src/trace/samplers/composite_sampler_factory.cc',
  'sdk/src/trace/samplers/composable_probability.cc',
  'sdk/src/trace/samplers/composable_parent_threshold.cc',
  'sdk/src/trace/samplers/composable_rule_based.cc',
  'sdk/src/trace/samplers/rule_based_predicate.cc',
  'sdk/src/trace/multi_recordable.cc',
  'sdk/src/trace/random_id_generator.cc',
  'sdk/src/trace/random_id_generator_factory.cc',
  'sdk/src/trace/tracer_config.cc',
)

# sdk/src/logs
logs_src = files(
  'sdk/src/logs/provider.cc',
  'sdk/src/logs/logger_provider.cc',
  'sdk/src/logs/logger_provider_factory.cc',
  'sdk/src/logs/logger.cc',
  'sdk/src/logs/exporter.cc',
  'sdk/src/logs/event_logger_provider.cc',
  'sdk/src/logs/event_logger_provider_factory.cc',
  'sdk/src/logs/event_logger.cc',
  'sdk/src/logs/simple_log_record_processor.cc',
  'sdk/src/logs/simple_log_record_processor_factory.cc',
  'sdk/src/logs/batch_log_record_processor.cc',
  'sdk/src/logs/batch_log_record_processor_options.cc',
  'sdk/src/logs/batch_log_record_processor_factory.cc',
  'sdk/src/logs/logger_config.cc',
  'sdk/src/logs/logger_context.cc',
  'sdk/src/logs/logger_context_factory.cc',
  'sdk/src/logs/multi_log_record_processor.cc',
  'sdk/src/logs/multi_log_record_processor_factory.cc',
  'sdk/src/logs/multi_recordable.cc',
  'sdk/src/logs/read_write_log_record.cc',
  'sdk/src/logs/readable_log_record.cc',
)

# sdk/src/metrics
metrics_src = files(
  'sdk/src/metrics/async_instruments.cc',
  'sdk/src/metrics/provider.cc',
  'sdk/src/metrics/meter_provider.cc',
  'sdk/src/metrics/meter_provider_factory.cc',
  'sdk/src/metrics/meter.cc',
  'sdk/src/metrics/meter_config.cc',
  'sdk/src/metrics/meter_context.cc',
  'sdk/src/metrics/meter_context_factory.cc',
  'sdk/src/metrics/metric_reader.cc',
  'sdk/src/metrics/multi_observer_result.cc',
  'sdk/src/metrics/instrument_metadata_validator.cc',
  'sdk/src/metrics/export/periodic_exporting_metric_reader.cc',
  'sdk/src/metrics/export/periodic_exporting_metric_reader_factory.cc',
  'sdk/src/metrics/export/periodic_exporting_metric_reader_options.cc',
  'sdk/src/metrics/state/filtered_ordered_attribute_map.cc',
  'sdk/src/metrics/state/metric_collector.cc',
  'sdk/src/metrics/state/observable_registry.cc',
  'sdk/src/metrics/state/sync_metric_storage.cc',
  'sdk/src/metrics/state/temporal_metric_storage.cc',
  'sdk/src/metrics/aggregation/drop_aggregation.cc',
  'sdk/src/metrics/aggregation/base2_exponential_histogram_aggregation.cc',
  'sdk/src/metrics/aggregation/base2_exponential_histogram_indexer.cc',
  'sdk/src/metrics/aggregation/histogram_aggregation.cc',
  'sdk/src/metrics/aggregation/lastvalue_aggregation.cc',
  'sdk/src/metrics/aggregation/sum_aggregation.cc',
  'sdk/src/metrics/data/circular_buffer.cc',
  'sdk/src/metrics/exemplar/reservoir.cc',
  'sdk/src/metrics/view/attributes_processor.cc',
  'sdk/src/metrics/view/instrument_selector_factory.cc',
  'sdk/src/metrics/view/meter_selector_factory.cc',
  'sdk/src/metrics/view/predicate.cc',
  'sdk/src/metrics/view/view_factory.cc',
  'sdk/src/metrics/view/view_registry.cc',
  'sdk/src/metrics/view/view_registry_factory.cc',
  'sdk/src/metrics/view/predicate_factory.cc',
  'sdk/src/metrics/sync_instruments.cc',
)

# sdk/src/configuration (core + default builders; YAML parser stays off)
configuration_src = files(
  'sdk/src/configuration/document_node.cc',
  'sdk/src/configuration/configured_sdk.cc',
  'sdk/src/configuration/sdk_builder.cc',
  'sdk/src/configuration/registry.cc',
  'sdk/src/configuration/composable_always_off_sampler_configuration.cc',
  'sdk/src/configuration/composable_always_on_sampler_configuration.cc',
  'sdk/src/configuration/composable_probability_sampler_configuration.cc',
  'sdk/src/configuration/composable_parent_threshold_sampler_configuration.cc',
  'sdk/src/configuration/composable_rule_based_sampler_configuration.cc',
  'sdk/src/configuration/trace_builder_utils.cc',
  'sdk/src/configuration/trace_builders.cc',
  'sdk/src/configuration/logs_builders.cc',
  'sdk/src/configuration/logs_builder_utils.cc',
  'sdk/src/configuration/metrics_builder_utils.cc',
  'sdk/src/configuration/metrics_builders.cc',
  'sdk/src/configuration/registry_factory.cc',
)

# exporters/ostream
ostream_src = files(
  'exporters/ostream/src/span_exporter.cc',
  'exporters/ostream/src/span_exporter_factory.cc',
  'exporters/ostream/src/console_span_builder.cc',
  'exporters/ostream/src/metric_exporter.cc',
  'exporters/ostream/src/metric_exporter_factory.cc',
  'exporters/ostream/src/console_push_metric_builder.cc',
  'exporters/ostream/src/log_record_exporter.cc',
  'exporters/ostream/src/log_record_exporter_factory.cc',
  'exporters/ostream/src/console_log_record_builder.cc',
)

# exporters/memory
memory_src = files(
  'exporters/memory/src/in_memory_span_exporter_factory.cc',
  'exporters/memory/src/in_memory_metric_exporter_factory.cc',
  'exporters/memory/src/in_memory_metric_data.cc',
)

opentelemetry_lib = static_library(
  'opentelemetry',
  common_src,
  sdk_base_src,
  trace_src,
  logs_src,
  metrics_src,
  configuration_src,
  ostream_src,
  memory_src,
  include_directories: otel_priv_inc,
  cpp_args: otel_args,
  dependencies: otel_deps,
  pic: true,
)

opentelemetry_dep = declare_dependency(
  link_with: opentelemetry_lib,
  include_directories: otel_pub_inc,
  compile_args: otel_args,
  dependencies: otel_deps,
)

meson.override_dependency('opentelemetry', opentelemetry_dep)
meson.override_dependency('opentelemetry-cpp', opentelemetry_dep)
