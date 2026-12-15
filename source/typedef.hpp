#ifndef _INCLUDED_typedef_hpp_
#define _INCLUDED_typedef_hpp_

#include <binder.hpp>
#include <util.hpp>
#include <class.hpp>
#include <iostream>

#include <clang/AST/DeclTemplate.h>

namespace binder {

/// check if user requested binding for the given declaration
bool is_binding_requested(clang::TypedefDecl const *T, Config const &config);

// check if user requested skipping for the given declaration
bool is_skipping_requested(clang::TypedefDecl const *T, Config const &config);

class TypedefBinder : public Binder 
{
public:
	TypedefBinder(clang::TypedefDecl const *t) : T(t), C(T->getUnderlyingType()->getAsCXXRecordDecl()) {}

	/// Generate string id that uniquly identify C++ binding object. For functions this is function prototype and for classes forward declaration.
	std::string id() const override;

	/// return Clang AST NamedDecl pointer to original declaration used to create this Binder
	clang::NamedDecl const *named_decl() const override { return C; };

	/// check if generator can create binding
	bool bindable() const override;

	/// check if user requested binding for the given declaration
	void request_bindings_and_skipping(Config const &, RequestFlags flags = RequestFlags::skipping | RequestFlags::binding) override;

	/// extract include needed for this generator and add it to includes vector
	void add_relevant_includes(IncludeSet &includes) const override {}

	/// generate binding code for this object and all its dependencies
	void bind(Context &) override;

	/// return vector of declarations that need to be binded before this one could
	std::vector<clang::CXXRecordDecl const *> dependencies() const override { return dependencies_; }

private:
	clang::TypedefDecl const *T;
	clang::CXXRecordDecl const *C;
	std::vector<clang::CXXRecordDecl const *> dependencies_;
};

}


#endif