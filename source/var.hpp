#ifndef _INCLUDED_var_hpp_
#define _INCLUDED_var_hpp_

#include <binder.hpp>

#include <clang/AST/DeclTemplate.h>
#include <config.hpp>

namespace binder {

/// check if user requested binding for the given declaration
bool is_binding_requested(clang::VarDecl const *V, Config const &config, clang::CXXRecordDecl const *C = NULL);

// check if user requested skipping for the given declaration
bool is_skipping_requested(clang::VarDecl const *V, Config const &config, clang::CXXRecordDecl const *C = NULL);
	
class VarBinder : public Binder 
{
public:
	VarBinder(clang::VarDecl const *v, clang::CXXRecordDecl const *c=NULL) : V(v), C(c) {}

	/// Generate string id that uniquly identify C++ binding object. For functions this is function prototype and for classes forward declaration.
	std::string id() const override;

	/// return Clang AST NamedDecl pointer to original declaration used to create this Binder
	clang::NamedDecl const *named_decl() const override {
		return V;
	};

	/// check if generator can create binding
	bool bindable() const override;

	/// check if user requested binding for the given declaration
	void request_bindings_and_skipping(Config const &, RequestFlags flags = RequestFlags::skipping | RequestFlags::binding) override;

	/// extract include needed for this generator and add it to includes vector
	void add_relevant_includes(IncludeSet &includes) const override;

	/// generate binding code for this object and all its dependencies
	void bind(Context &) override;

	/// return vector of declarations that need to be binded before this one could
	std::vector<clang::CXXRecordDecl const *> dependencies() const override { return dependencies_; }

private:
	clang::VarDecl const *V;
	clang::CXXRecordDecl const *C;
	std::vector<clang::CXXRecordDecl const *> dependencies_;
};


}
#endif