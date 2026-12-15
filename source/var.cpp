#include <var.hpp>

#include <clang/AST/DeclTemplate.h>
#include <fmt/format.h>

#include <config.hpp>
#include <util.hpp>
#include <type.hpp>
#include <class.hpp>

#include <iostream>

using llvm::errs;
using llvm::outs;

using namespace fmt::literals;
using namespace clang;

namespace binder {

/// check if user requested binding for the given declaration
bool is_binding_requested(VarDecl const *V, Config const &config, CXXRecordDecl const *C) 
{
	// check if the alias was explicitly requested:
	if( config.is_var_binding_requested(V->getQualifiedNameAsString())) return true;

	bool binding = config.is_namespace_binding_requested(namespace_from_named_decl(V));
	if( C ) return binding && is_binding_requested(C, config);
	else return binding;
}

// check if user requested skipping for the given declaration
bool is_skipping_requested(VarDecl const *V, Config const &config, CXXRecordDecl const *C)
{
	// check if typedef was requested to skip or bind explicitly:
	if( config.is_var_skipping_requested(V->getQualifiedNameAsString()) ) return true;
	if( config.is_var_binding_requested(V->getQualifiedNameAsString()) ) return false;

	bool skipping = config.is_namespace_skipping_requested(namespace_from_named_decl(V));
	if( C ) return skipping && is_skipping_requested(C, config);
	else return skipping;
}

std::string VarBinder::id() const 
{
	return V->getNameAsString();
}

bool VarBinder::bindable() const 
{
	return !skipping_requested();
}

void VarBinder::request_bindings_and_skipping(Config const &config, RequestFlags flags) 
{
	// check if skipping for this alias specifically or the underlying type is requested:
	if( (flags & RequestFlags::skipping) and is_skipping_requested(V, config, C) ) Binder::request_skipping();
	else if( (flags & RequestFlags::binding) and is_binding_requested(V, config, C) ) Binder::request_bindings();
}

void VarBinder::add_relevant_includes(IncludeSet &includes) const 
{
	add_relevant_include_for_decl(V, includes);
	if( C ){
		add_relevant_include_for_decl(C, includes);
	}
}

void VarBinder::bind(Context &context) 
{
	if( is_binded() ) return;
	
	string const module_name = context.module_variable_name(namespace_from_named_decl(V));
	string const attribute_name = V->getNameAsString();
	string const var_name = V->getQualifiedNameAsString();

	if( C ) {
		dependencies_.push_back(C);
	}
	
	code() = "\t" + R"({}.attr("{}")={};)"_format(module_name, attribute_name, var_name) + "\n\n";
}

}