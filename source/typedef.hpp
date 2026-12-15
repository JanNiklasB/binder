#ifndef _INCLUDED_typedef_hpp_
#define _INCLUDED_typedef_hpp_

#include <binder.hpp>
#include <util.hpp>
#include <class.hpp>
#include <iostream>

namespace binder {

class TypedefBinder : public Binder {
public:
	TypedefBinder(clang::TypedefDecl const *t) : T(t), C(T->getUnderlyingType()->getAsCXXRecordDecl()) {}

	std::string id() const override;
	clang::NamedDecl const *named_decl() const override {return C;};
	bool bindable() const override;
	void request_bindings_and_skipping(Config const &, RequestFlags flags = RequestFlags::skipping | RequestFlags::binding) override;
	void add_relevant_includes(IncludeSet &includes) const override {}
	void bind(Context &) override;
	std::vector<clang::CXXRecordDecl const *> dependencies() const override { return dependencies_; }

private:
	clang::TypedefDecl const *T;
	clang::CXXRecordDecl const *C;
	std::vector<clang::CXXRecordDecl const *> dependencies_;
};

}


#endif