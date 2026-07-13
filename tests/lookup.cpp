#include "pugixml_dom.hpp"

#include <atomic>
#include <climits>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <thread>
#include <vector>

#define CHECK(e) do { if (!(e)) { std::fprintf(stderr, "%d: %s\n", __LINE__, #e); std::abort(); } } while (false)
#define T(s) PUGIXML_TEXT(s)

namespace
{
	using namespace pugi;
	using string = std::basic_string<char_t>;

	string key(unsigned i)
	{
		auto digits = std::to_string(i);
		return T("item") + string(digits.begin(), digits.end());
	}

	xml_node populate(xml_document& doc)
	{
		xml_node r = doc.append_child(T("root"));
		for (unsigned i = 0; i < 128; ++i)
		{
			auto k = key(i);
			r.append_attribute(k.c_str()) = i;
			r.append_child(k.c_str()).append_attribute(T("id")) = k.c_str();
		}
		return r;
	}

	void prepare(xml_node r)
	{
		CHECK(r.build_child_index());
		CHECK(r.build_attribute_index());
		CHECK(r.build_child_attribute_index(T("id")));
	}

	void edits()
	{
		xml_document d;
		CHECK(!xml_node().build_child_index() && !d.build_attribute_index());
		CHECK(!d.build_child_attribute_index(nullptr));
		auto r = populate(d);
		prepare(r);
		auto last = r.last_child();
		CHECK(!r.child(T("item128")) && r.child(T("item127")) == last);
		CHECK(!r.attribute(T("item128")) && r.attribute(T("item127")).as_int() == 127);
		CHECK(r.find_child_by_attribute(T("item127"), T("id"), T("item127")) == last);
		CHECK(r.find_child_by_attribute(T("id"), T("item127")) == last);
		CHECK(!r.find_child_by_attribute(T("item1"), T("id"), T("item127")));
	#ifdef PUGIXML_HAS_STRING_VIEW
		auto view = string_view_t(T("item127rest"), 7);
		CHECK(xml_node_view(r)[view].node() == last);
		CHECK(r.attribute(view) == r.last_attribute());
		CHECK(!r.child(string_view_t(T("item127\0"), 8)));
		CHECK(!r.child(string_view_t()));
		CHECK(r.first_child().next_sibling(view) == last);
		CHECK(last.previous_sibling(string_view_t(T("item3!"), 5)) == r.child(T("item3")));
	#endif
		CHECK(last.set_name(T("new")));
		CHECK(!r.child(T("item127")) && r.child(T("new")) == last);
		CHECK(r.find_child_by_attribute(T("new"), T("id"), T("item127")) == last);
		auto a = last.attribute(T("id"));
		a = 456;
		CHECK(!r.find_child_by_attribute(T("id"), T("item127")));
		CHECK(r.find_child_by_attribute(T("id"), T("456")) == last);
		prepare(r);
		CHECK(a.set_name(T("code")));
		CHECK(!r.find_child_by_attribute(T("id"), T("456")));
		CHECK(r.build_child_attribute_index(T("code")));
		CHECK(last.remove_attribute(a));
		CHECK(!r.find_child_by_attribute(T("code"), T("456")));
		prepare(r);
		auto tail = r.last_attribute();
		CHECK(tail.set_name(T("renamed")));
		CHECK(r.attribute(T("renamed")) == tail && !r.attribute(T("item127")));
		prepare(r);
		auto duplicate = r.insert_attribute_before(T("renamed"), tail);
		CHECK(r.attribute(T("renamed")) == duplicate);
		CHECK(r.build_attribute_index() && r.remove_attribute(duplicate));
		CHECK(r.attribute(T("renamed")) == tail);

		auto n = r.child(T("item42"));
		prepare(r);
		auto copy = r.insert_copy_before(n, n);
		CHECK(r.child(T("item42")) == copy);
		prepare(r);
		CHECK(r.find_child_by_attribute(T("id"), T("item42")) == copy);
		CHECK(r.append_move(copy) == copy);
		CHECK(r.child(T("item42")) == n);
		auto other = d.append_child(T("other"));
		other.append_child(T("z")).append_attribute(T("id")) = T("z");
		prepare(r);
		CHECK(other.build_child_index() && other.build_child_attribute_index(T("id")));
		CHECK(other.prepend_move(n) == n);
		CHECK(r.find_child_by_attribute(T("id"), T("item42")) == copy);
		CHECK(other.find_child_by_attribute(T("id"), T("item42")) == n);
		CHECK(r.child(T("item42")) == copy && other.child(T("item42")) == n);
		prepare(r);
		CHECK(copy.build_attribute_index());
		CHECK(r.remove_child(copy));
		CHECK(!r.child(T("item42")) && !r.find_child_by_attribute(T("id"), T("item42")));
		const char extra[] = "<extra id='extra'/>";
		prepare(r);
		CHECK(r.append_buffer(extra, sizeof(extra) - 1));
		CHECK(r.child(T("extra")) == r.find_child_by_attribute(T("id"), T("extra")));
		prepare(r);
		CHECK(r.remove_attributes() && !r.attribute(T("renamed")));
		CHECK(r.remove_children() && !r.child(T("extra")));
		CHECK(!r.build_child_attribute_index(T("id")));
	}

	void order()
	{
		xml_document d;
		auto r = d.append_child(T("r"));
		std::vector<xml_node> nodes;
		for (unsigned i = 0; i < 257; ++i)
		{
			xml_node n = r.append_child(i % 11 ? node_element : node_comment);
			if (i % 11) CHECK(n.set_name(key(i % 13).c_str()));
			nodes.push_back(n);
		}
		CHECK(r.build_child_index());
		for (unsigned i = 0; i < nodes.size(); ++i)
			for (unsigned j = 0; j < 16; ++j)
			{
				string k = key(j);
				auto next = nodes[i].next_sibling();
				auto prev = nodes[i].previous_sibling();
				while (next && next.name() != k) next = next.next_sibling();
				while (prev && prev.name() != k) prev = prev.previous_sibling();
				CHECK(nodes[i].next_sibling(k.c_str()) == next);
				CHECK(nodes[i].previous_sibling(k.c_str()) == prev);
			}
		auto first = r.child(T("item1"));
		CHECK(first && first.next_sibling(T("item1")));
		first.prepend_attribute(T("code")) = T("unchanged");
		first.append_attribute(T("id")) = T("dup");
		first.append_attribute(T("id")) = T("second");
		auto another = first.next_sibling(T("item1"));
		another.append_attribute(T("id")) = T("dup");
		CHECK(r.build_child_attribute_index(T("id")));
		CHECK(r.find_child_by_attribute(T("id"), T("second")) == first);
		CHECK(r.find_child_by_attribute(T("id"), T("dup")) == first);
		CHECK(first.remove_attributes());
		CHECK(r.find_child_by_attribute(T("id"), T("dup")) == another);
		auto attr = another.attribute(T("id"));
		attr = T("");
		CHECK(r.build_child_attribute_index(T("id")));
		CHECK(r.find_child_by_attribute(T("id"), T("")) == another);
		attr = true;
		CHECK(r.find_child_by_attribute(T("id"), T("true")) == another);
	}

#ifndef PUGIXML_NO_XPATH
	void paths()
	{
		xml_document d;
		CHECK(d.load_string(T("<r a='1' xmlns='u'><?x pi?><x id='a' id='b'/><y id='b'/><x id='b' id='b'/><x id='b'/></r>"), parse_default | parse_pi));
		auto r = d.document_element();
		xpath_variable_set vars;
		CHECK(vars.set(T("v"), T("b")));
		const char_t* paths[] = {T("x"), T("x[1]"), T("x[last()]"), T("x[@id='b']"),
			T("*[@id=$v]"), T("x[@id='b'][2]"), T("x[2][@id='b']"), T("x[@id='b'][last()]"),
			T("x[@id='z']"), T("@a"), T("@xmlns"), T("x/@id"), T("node()[@id='b']")};
		d.set_auto_indexing(false);
		for (auto expr: paths)
		{
			xpath_query query(expr, &vars);
			d.clear_indexes();
			auto expected = query.evaluate_node_set(r);
			prepare(r);
			auto result = query.evaluate_node_set(r);
			CHECK(result.size() == expected.size());
			for (size_t i = 0; i < result.size(); ++i) CHECK(result[i] == expected[i]);
			if (!result.empty()) CHECK(query.evaluate_node(r) == result.first());
		}
	}
#endif

	void conversions()
	{
		xml_document d;
		auto a = d.append_child(T("r")).append_attribute(T("number"));
		for (unsigned i = 1; i <= 1000000000; i *= 10)
		{
			a = i;
			CHECK(a.as_int() == static_cast<int>(i) && a.as_uint() == i);
			if (i == 1000000000) break;
		}
		a = T("123456789tail");
		CHECK(a.as_int() == 123456789);
		a = T("  -12");
		CHECK(a.as_int() == -12 && a.as_uint() == 0);
		a = T("0x1fe");
		CHECK(a.as_int() == 510);
		a = T("000000003");
		CHECK(a.as_int() == 3);
		a = T("4294967296");
		CHECK(a.as_uint() == UINT_MAX && a.as_int() == INT_MAX);
	#ifdef PUGIXML_HAS_LONG_LONG
		CHECK(a.as_ullong() == 4294967296ull);
		a = T("18446744073709551616");
		CHECK(a.as_ullong() == ULLONG_MAX && a.as_llong() == LLONG_MAX);
	#endif
	}

	void names()
	{
		xml_document d;
		xml_node r = d.append_child(T("root"));
		for (unsigned len = 1; len <= 65; ++len)
		{
			string k(len, T('x'));
			r.append_attribute(k.c_str()) = len;
			r.append_child(k.c_str()).append_attribute(T("id")) = k.c_str();
		}
		prepare(r);
		for (unsigned len = 1; len <= 65; ++len)
		{
			string k(len, T('x'));
			auto n = r.child(k.c_str());
			CHECK(n && n == r.find_child_by_attribute(T("id"), k.c_str()));
			CHECK(r.attribute(k.c_str()).as_uint() == len);
		#ifdef PUGIXML_HAS_STRING_VIEW
			std::vector<char_t> unpadded(len + 1, T('x'));
			string_view_t view(unpadded.data() + 1, len);
			CHECK(r.child(view) == n && r.attribute(view).as_uint() == len);
			for (size_t i = 1; i <= len; ++i)
			{
				unpadded[i] = T('y');
				CHECK(!r.child(view) && !r.attribute(view));
				unpadded[i] = T('x');
			}
		#endif
		}
	}

	void many_parents()
	{
		xml_document d;
		auto r = d.append_child(T("root"));
		for (unsigned i = 0; i < 200; ++i)
		{
			auto parent = r.append_child(T("parent"));
			parent.append_attribute(T("name")) = i;
			parent.append_child(T("first"));
			parent.append_child(T("last")).append_attribute(T("id")) = i;
			prepare(parent);
		}
		CHECK(r.build_child_index() && r.build_child_attribute_index(T("name")));
		auto doomed = r.first_child().next_sibling();
		CHECK(r.remove_child(doomed));
		unsigned i = 0;
		for (auto parent: r.children())
		{
			if (i == 1) ++i;
			CHECK(parent.attribute(T("name")).as_uint() == i);
			auto last = parent.child(T("last"));
			CHECK(last && parent.find_child_by_attribute(T("id"), last.attribute(T("id")).value()) == last);
			++i;
		}
		CHECK(i == 200);
		CHECK(r.remove_children());
		d.clear_indexes();
	}

	void lifetimes()
	{
		xml_document d;
		auto r = populate(d);
		prepare(r);
		CHECK(d.build_child_index());
	#ifdef PUGIXML_HAS_MOVE
		xml_document moved(std::move(d));
		CHECK(moved.child(T("root")) == r);
		prepare(r);
		d = std::move(moved);
	#endif
		CHECK(d.child(T("root")) == r && r.child(T("item99")));
		xml_document copy;
		copy.reset(d);
		d.reset();
		CHECK(copy.first_child().child(T("item99")));
		xml_document_parser parser;
		for (const char* name: {"one", "two", "three"})
		{
			auto text = std::string("<r><") + name + "/></r>";
			CHECK(parser.load_buffer(text.data(), text.size()));
			auto root = parser.document().first_child();
			CHECK(root.build_child_index());
			CHECK(root.child(string(name, name + std::char_traits<char>::length(name)).c_str()));
		}
	}

	std::atomic<int> calls, fail_at;
	allocation_function original;
	void* counted(size_t size)
	{
		return ++calls == fail_at ? nullptr : original(size);
	}

	void small_buffers()
	{
		xml_document d;
		std::string source = "<r><x id='42'>hello</x></r>";
		CHECK(d.load_buffer(source.data(), source.size()));
		source.clear();
		auto root = d.document_element();
		auto x = root.first_child();
		CHECK(root.build_child_attribute_index(T("id")));
		CHECK(string(x.child_value()) == T("hello"));
		CHECK(x.offset_debug() == 4);
	#ifdef PUGIXML_HAS_MOVE
		xml_document moved(std::move(d));
		CHECK(moved.document_element() == root);
		CHECK(root.find_child_by_attribute(T("id"), T("42")) == x);
		CHECK(x.offset_debug() == 4);
		d = std::move(moved);
	#endif
		CHECK(d.remove_children());
		CHECK(d.append_child(T("new")).append_attribute(T("value")).set_value(42));
		CHECK(!d.load_buffer("<x", 2));
		CHECK(d.load_buffer("<ok/>", 5));
		CHECK(d.child(T("ok")));
		d.reset();

		original = get_memory_allocation_function();
		auto release = get_memory_deallocation_function();
		calls = 0;
		fail_at = 1;
		set_memory_management_functions(counted, release);
		CHECK(d.load_buffer("<r/>", 4).status == status_out_of_memory);
		fail_at = 0;
		calls = 0;
		CHECK(d.load_buffer("<r/>", 4));
	#if !defined(PUGIXML_WCHAR_MODE) && !defined(PUGIXML_COMPACT) && !defined(PUGIXML_MEMORY_PAGE_SIZE)
		CHECK(calls == 1);
	#endif
		d.reset();
		set_memory_management_functions(original, release);
		calls = 0;
	}

	void budgets()
	{
		xml_document d;
		d.set_auto_indexing(false);
		d.reset();
		auto r = populate(d);
		original = get_memory_allocation_function();
		auto release = get_memory_deallocation_function();
		set_memory_management_functions(counted, release);
		for (int i = 0; i < 128; ++i) CHECK(r.child(T("item127")));
		CHECK(calls == 0);
		d.set_auto_indexing(true);
		for (int i = 0; i < 256; ++i) CHECK(r.child(T("item1")));
		CHECK(r.child(T("item127")) && calls == 0);
		for (int i = 0; i < 16; ++i) CHECK(r.child(T("item127")));
		CHECK(calls > 0);
		d.clear_indexes();
		for (int i: {1, 2, 3})
		{
			calls = 0;
			fail_at = i;
			bool built = r.build_child_index();
			CHECK(built == (i == 3));
			CHECK(r.child(T("item8")).next_sibling(T("item126")) == r.child(T("item126")));
			d.clear_indexes();
		}
		fail_at = 0;
		set_memory_management_functions(original, release);
	}

	void concurrent()
	{
		xml_document d;
		auto r = populate(d);
		auto last = r.last_child();
		std::vector<std::thread> workers;
		for (unsigned i = 0; i < 8; ++i)
			workers.emplace_back([=] {
				for (unsigned j = 0; j < 3000; ++j)
				{
					CHECK(r.child(T("item127")) == last);
					CHECK(r.attribute(T("item126")).as_int() == 126);
					CHECK(r.find_child_by_attribute(T("id"), T("item127")) == last);
					CHECK(last.previous_sibling(T("item1")) == r.child(T("item1")));
				}
			});
		for (auto& w: workers) w.join();
	}
}

int main()
{
	edits();
	order();
#ifndef PUGIXML_NO_XPATH
	paths();
#endif
	conversions();
	names();
	many_parents();
	lifetimes();
	small_buffers();
	budgets();
	concurrent();
}
