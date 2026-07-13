#include "pugixml.hpp"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

// Build the same translation unit against each revision's header and library.
// Each line reports the median nanoseconds per batch and a result checksum.
namespace
{
	using namespace pugi;
	volatile size_t sink;

	template <class F> void measure(const std::string& label, F fn)
	{
		auto time = [&](size_t n) {
			auto t = std::chrono::steady_clock::now();
			for (size_t i = 0; i < n; ++i) sink = fn();
			return std::chrono::duration<double, std::nano>(std::chrono::steady_clock::now() - t).count();
		};
		size_t n = 1;
		while (time(n) < 1500000) n *= 2;
		double samples[7];
		for (auto& t: samples) t = time(n) / n;
		std::sort(samples, samples + 7);
		std::printf("%s %.2f %zu\n", label.c_str(), samples[3], size_t(sink));
		std::fflush(stdout);
	}

	using text = std::basic_string<char_t>;
	text native(const std::string& s) { return text(s.begin(), s.end()); }
	std::string key(unsigned i) { return "item" + std::to_string(10000000 + i); }

	void test(unsigned n)
	{
		std::string label = std::to_string(n) + "/";
		std::string xml = "<r", rows = "<r>";
		for (unsigned i = 0; i < n; ++i)
		{
			xml += " " + key(i) + "='x'";
			rows += "<item id='" + key(i) + "'/>";
		}
		xml += ">";
		for (unsigned i = 0; i < n; ++i) xml += "<" + key(i) + "/>";
		xml += "</r>";
		rows += "</r>";

		auto parse = [](xml_document& d, const std::string& s) {
			if (!d.load_buffer(s.data(), s.size())) std::abort();
			return d.document_element();
		};
		xml_document doc, items;
		auto root = parse(doc, xml), list = parse(items, rows);
		std::vector<text> hits, misses;
		for (unsigned i = 0; i < 256; ++i)
		{
			hits.push_back(native(key((i * 1699) % n)));
			misses.push_back(native(key(i + n)));
		}
		auto lookup = [&](xml_node parent, const auto& keys, unsigned count) {
			size_t sum = 0;
			for (unsigned i = 0; i < count; ++i) sum += !parent.child(keys[i].c_str()).empty();
			return sum;
		};
		auto ids = [&](xml_node parent) {
			size_t sum = 0;
			for (auto& k: hits) sum += !parent.find_child_by_attribute(PUGIXML_TEXT("item"), PUGIXML_TEXT("id"), k.c_str()).empty();
			return sum;
		};
		measure(label + "parse", [&] { xml_document d; return !parse(d, xml).empty(); });
		measure(label + "child", [&] { return lookup(root, hits, 256); });
		measure(label + "miss", [&] { return lookup(root, misses, 256); });
		measure(label + "attr", [&] {
			size_t sum = 0;
			for (auto& k: hits) sum += !root.attribute(k.c_str()).empty();
			return sum;
		});
		measure(label + "id", [&] { return ids(list); });
		measure(label + "siblings", [&] {
			size_t sum = 0;
			auto first = root.first_child();
			for (auto& k: hits) sum += !first.next_sibling(k.c_str()).empty();
			return sum;
		});
		measure(label + "traverse", [&] {
			size_t sum = 0;
			for (auto x: list.children(PUGIXML_TEXT("item"))) sum += x.attribute(PUGIXML_TEXT("id")).value()[0];
			return sum;
		});
#ifndef PUGIXML_NO_XPATH
		auto expression = "item[@id='" + key(n - 1) + "']";
		xpath_query query(native(expression).c_str());
		measure(label + "xpath", [&] { return !query.evaluate_node(list).node().empty(); });
#endif
		auto last = native(key(n - 1));
		measure(label + "parse+last", [&] {
			xml_document d;
			return !parse(d, xml).child(last.c_str()).empty();
		});
		for (unsigned q: {16u, 256u})
			measure(label + "parse+" + std::to_string(q), [&] {
				xml_document d;
				return lookup(parse(d, xml), hits, q);
			});
		measure(label + "parse+ids", [&] { xml_document d; return ids(parse(d, rows)); });
	}
}

int main()
{
	for (unsigned n: {1, 4, 8, 32, 256, 4096}) test(n);
}
