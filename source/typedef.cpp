#include "typedef.hpp"

#include <clang/AST/DeclTemplate.h>
#include <fmt/format.h>
#include <string>

#include <function.hpp>
#include <config.hpp>
#include <util.hpp>
#include <type.hpp>
#include <class.hpp>
#include <enum.hpp>
#include <options.hpp>

using namespace clang;
using namespace std;
using namespace fmt::literals;

namespace binder{

/// check if user requested binding for the given declaration
bool is_binding_requested(TypedefDecl const *T, Config const &config) 
{
	// check if the alias was explicitly requested:
	if( config.is_class_binding_requested(T->getQualifiedNameAsString())) return true;

	if( !T->getUnderlyingType()->isRecordType() ) return false;
	std::map<string, string> const &external_binders = Config::get().binders();
	if( external_binders.count(T->getUnderlyingType()->getAsCXXRecordDecl()->getQualifiedNameAsString()) ) return false;
	return is_binding_requested(T->getUnderlyingType()->getAsCXXRecordDecl(), config);
}

// check if user requested skipping for the given declaration
bool is_skipping_requested(TypedefDecl const *T, Config const &config)
{
	// check if typedef was requested to skip or bind explicitly:
	if( config.is_class_skipping_requested(T->getQualifiedNameAsString()) ) return true;
	if( config.is_class_binding_requested(T->getQualifiedNameAsString()) ) return false;

	if( !T->getUnderlyingType()->isRecordType() ) return true;
	std::map<string, string> const &external_binders = Config::get().binders();
	if( external_binders.count(T->getUnderlyingType()->getAsCXXRecordDecl()->getQualifiedNameAsString()) ) return true;
	return is_skipping_requested(T->getUnderlyingType()->getAsCXXRecordDecl(), config);
}

string TypedefBinder::id() const 
{
	// name of template and name of future attribute
	return T->getNameAsString();
}

bool TypedefBinder::bindable() const 
{
	return !skipping_requested();
}

void TypedefBinder::request_bindings_and_skipping(Config const &config, RequestFlags flags) 
{
	// check if skipping for this alias specifically or the underlying type is requested:
	if( (flags & RequestFlags::skipping) and is_skipping_requested(T, config) ) Binder::request_skipping();
	else if( (flags & RequestFlags::binding) and is_binding_requested(T, config) ) Binder::request_bindings();
}

void TypedefBinder::bind(Context &context) 
{
	if( is_binded() ) return;

	string const alias = T->getNameAsString();
	string const alias_module_name = context.module_variable_name(namespace_from_named_decl(T));

	string const original_name = python_class_name(C);
	string const original_module_name = context.module_variable_name(namespace_from_named_decl(C));

	if( is_bindable(C) and !is_skipping_requested(C, Config::get()) ) {
		dependencies_.push_back(C);
	}

	code() = "\t" + R"({}.attr("{}")={}.attr("{}");)"_format(alias_module_name, alias, original_module_name, original_name) + "\n\n";
}

}