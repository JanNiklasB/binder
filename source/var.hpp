#ifndef _INCLUDED_var_hpp_
#define _INCLUDED_var_hpp_

#include <binder.hpp>

namespace binder {
	
class VarBinder : public Binder {
	public:
	VarBinder(clang::VarDecl const *v, clang::CXXRecordDecl const *c=NULL) : V(v), C(c) {}

	std::string id() const override;
	clang::NamedDecl const *named_decl() const override {return V;};
	bool bindable() const override;
	void request_bindings_and_skipping(Config const &, RequestFlags flags = RequestFlags::skipping | RequestFlags::binding) override;
	void add_relevant_includes(IncludeSet &includes) const override;
	void bind(Context &) override;
	std::vector<clang::CXXRecordDecl const *> dependencies() const override { return dependencies_; }

private:
	clang::VarDecl const *V;
	clang::CXXRecordDecl const *C;
	std::vector<clang::CXXRecordDecl const *> dependencies_;
};


}
#endif