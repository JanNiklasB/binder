// -*- mode:c++;tab-width:2;indent-tabs-mode:t;show-trailing-whitespace:t;rm-trailing-spaces:t -*-
// vi: set ts=2 noet:
//
// Copyright (c) 2016 Sergey Lyskov <sergey.lyskov@jhu.edu>
//
// All rights reserved. Use of this source code is governed by a
// MIT license that can be found in the LICENSE file.

/// @file   binder/main.cpp
/// @brief  Main
/// @author Sergey Lyskov

// Declares clang::SyntaxOnlyAction.
#include "clang/AST/ASTConsumer.h"
#include "clang/AST/ASTContext.h"
#include "clang/Frontend/FrontendActions.h"
#include "clang/Tooling/CommonOptionsParser.h"
#include "clang/Tooling/Tooling.h"

#include <clang/AST/Decl.h>
#include <clang/AST/Comment.h>
#include <clang/AST/RecursiveASTVisitor.h>
#include <clang/AST/DeclTemplate.h>
#include <clang/Sema/Sema.h>
#include <clang/Sema/SemaConsumer.h>
#include <clang/Basic/Diagnostic.h>
#include <clang/Basic/SourceLocation.h>
#include <clang/Frontend/CompilerInstance.h>

#include <class.hpp>
#include <config.hpp>
#include <context.hpp>
#include <enum.hpp>
#include <function.hpp>
#include <iostream>
#include <options.hpp>
#include <typedef.hpp>
#include <var.hpp>
#include <util.hpp>

using namespace clang::tooling;
using namespace llvm;


// CommonOptionsParser declares HelpMessage with a description of the common
// command-line options related to the compilation database and input files.
// It's nice to have this help message in all tools.
static cl::extrahelp CommonHelp(CommonOptionsParser::HelpMessage);

// A help message for this specific tool can be added afterwards.
static cl::extrahelp MoreHelp("\nMore help text...\n");


using binder::Config;

using namespace clang;

using std::string;

inline bool can_instantiate(ClassTemplateSpecializationDecl *spec) {
	if( spec->isCompleteDefinition() ) return true;
	if( spec->isInvalidDecl() ) return false;

	ClassTemplateDecl *tmpl = spec->getSpecializedTemplate();
	// primary template is defined
	if( tmpl->getTemplatedDecl()->getDefinition() ) return true;

	// A partial specialization may be defined even if the primary is not
	SmallVector<ClassTemplatePartialSpecializationDecl *, 4> partials;
	tmpl->getPartialSpecializations(partials);
	for( auto *p : partials ) if( p->getDefinition() ) return true;

	return false;
}

class ClassVisitor : public RecursiveASTVisitor<ClassVisitor>
{
public:
	explicit ClassVisitor(DeclContext *dc) /*: decl_context(dc)*/ {}

	virtual ~ClassVisitor() {}

	virtual bool VisitEnumDecl(EnumDecl *record)
	{
		errs() << "ClassVisitor EnumDecl: " << record->getQualifiedNameAsString() << "\n";
		record->dump();
		return true;
	}

private:
	// DeclContext *decl_context;
};

string wrap_CXXRecordDecl(CXXRecordDecl *R)
{
	ClassVisitor v{R};
	v.TraverseDecl(R);
	// R->dump();
	return "";
}


class BinderVisitor : public RecursiveASTVisitor<BinderVisitor>
{
public:
	explicit BinderVisitor(CompilerInstance *ci) : ast_context(&(ci->getASTContext()))
	{
		Config &config = Config::get();

		config.root_module = O_root_module;
		config.prefix = O_prefix;
		config.maximum_file_length = O_max_file_size;
		config.skip_line_number = O_skip_line_number;

		config.namespaces_to_bind = O_bind;
		config.namespaces_to_skip = O_skip;

		if( O_config.size() ) config.read(O_config);
		if( O_suppress_errors ) {
			clang::DiagnosticsEngine &di = ci->getDiagnostics();
#if( LLVM_VERSION_MAJOR < 10 )
			di.setSuppressAllDiagnostics();
#else
			di.setSuppressAllDiagnostics(true);
#endif
		}
	}

	virtual ~BinderVisitor() {}

	void setSema(Sema *sema) { this->sema = sema; }

	bool shouldVisitTemplateInstantiations() const { return true; }

	virtual bool VisitFunctionDecl(FunctionDecl *F)
	{
		if( F->isCXXInstanceMember() or isa<CXXMethodDecl>(F) ) return true;

		if( binder::is_bindable(F) ) {
			binder::BinderOP b = std::make_shared<binder::FunctionBinder>(F);
			context.add(b);
		}
		else if( F->isOverloadedOperator() and F->getNameAsString() == "operator<<" ) {
			// outs() << "Adding insertion operator: " << binder::function_pointer_type(F) << "\n";
			context.add_insertion_operator(F);
		}

		return true;
	}

	virtual bool VisitCXXRecordDecl(CXXRecordDecl *C)
	{
		if( C->isCXXInstanceMember() or C->isCXXClassMember() ) return true;

		if( binder::is_bindable(C) ) {
			binder::BinderOP b = std::make_shared<binder::ClassBinder>(C);
			context.add(b);
		}

		return true;
	}

	virtual bool VisitVarDecl(VarDecl* V) 
	{
		if( 
			V->getNameAsString().empty()  // would throw error otherwise later
			|| isa<ParmVarDecl>(V)  // no function parameter
			|| !V->isFileVarDecl()  // if it is not file scoped
			|| V->getDescribedVarTemplate()  // no templates
			|| isa<VarTemplatePartialSpecializationDecl>(V)  // no templates
			|| V->isInAnonymousNamespace()  // no anonymous namespace
			|| V->isCXXClassMember()  // no class members
		) return true;

		QualType QT = V->getType();
		if( QT->isDependentType() ) return true;  // no vars depenend on template parameter

		CXXRecordDecl *RD = NULL;

		if(
			QT->isArithmeticType()  // bind arithmetic types (integer, floats, chars, etc.)
			|| QT->isEnumeralType()  // bind instances of enum
			|| (QT->isPointerType() && QT->getPointeeType().isConstQualified() && QT->getPointeeType()->isCharType())  // bind strings
		) {
			/* Nothing to do here */
		} else if ( RD = QT->getAsCXXRecordDecl() ) {  // bind instances of classes, ensure dependencies are handled later by setting RD!=NULL
			if (
				!RD->hasDefinition()
				|| RD->isAnonymousStructOrUnion()
				|| RD->getName().empty()
				|| (RD && !binder::is_bindable(RD))
			) return true;
		}
		else return true;  // ignore everything else

		if( RD ) VisitCXXRecordDecl(RD);  // ensure underlying class is correctly bound first

		binder::BinderOP b = std::make_shared<binder::VarBinder>(V, RD);
		context.add(b);

		return true;
	}

	// virtual bool VisitClassTemplateSpecializationDecl(ClassTemplateSpecializationDecl *C) {
	// 	if( FullSourceLoc(C->getLocation(), ast_context->getSourceManager() ).isInSystemHeader() ) return true;
	// 	errs() << "Visit ClassTemplateSpecializationDecl:" << C->getQualifiedNameAsString() << binder::template_specialization(C) << "\n";
	// 	C->dump();
	//     return true;
	// }

	// virtual bool VisitTemplateDecl(TemplateDecl *record) {
	// 	//if( FullSourceLoc(record->getLocation(), ast_context->getSourceManager() ).isInSystemHeader() ) return true;
	// 	errs() << "Visit TemplateDecl: " << record->getQualifiedNameAsString() << "\n";
	// 	//record->dump();
	//     return true;
	// }

	// virtual bool VisitClassTemplateDecl(ClassTemplateDecl *record) {
	// 	//if( FullSourceLoc(record->getLocation(), ast_context->getSourceManager() ).isInSystemHeader() ) return true;
	// 	errs() << "Visit ClassTemplateDecl: " << record->getQualifiedNameAsString() << binder::template_specialization( record->getTemplatedDecl() ) << "\n";
	// 	//record->dump();
	//     return true;
	// }

	/// Only bind typedefs to Record Types like class and struct
	virtual bool VisitTypedefDecl(TypedefDecl *T) 
	{
		// Ensure the underlying class/struct/enum exists and later bound:
		QualType QT = T->getUnderlyingType();
		if( QT->isDependentType() ) return true;  // no typedefs depenend on template parameter

		if( QT->isRecordType() ) {  // only handle typedefs that reference record types
			CXXRecordDecl *RD = QT->getAsCXXRecordDecl();
			if( !RD ) return true;
			if( 
				T->getNameAsString().empty() || RD->getNameAsString().empty()  // need to be named, otherwise we cannot create bindings
				|| RD->isInStdNamespace() || RD->isStdNamespace()  // ignore everything in for and in std namespace
				|| T->isCXXClassMember() // only global typedefs
			) return true;

			// ensure referenced templates are instanced before attempting to bind them
			if( isa<ClassTemplateSpecializationDecl>(RD) && sema && !RD->isCompleteDefinition()) {
				auto spec = cast<ClassTemplateSpecializationDecl>(RD);
				if ( !can_instantiate(spec) ) return true;

				// guarantee that the underlying type is instantiated so clang picks it up during ClassBinder::bind
				sema->RequireCompleteType(T->getLocation(), QT, clang::diag::err_incomplete_type);
				// reevaluate:
				sema->PerformPendingInstantiations();
			}

			// Bind underlying type just in case it is not bound yet
			VisitCXXRecordDecl(RD);

			// Add the alias to the list of aliases (regardless if underlying type is already bound or not):
			if( RD->isCXXInstanceMember() or RD->isCXXClassMember() ) return true;  // same check as in VisitCXXRecordDecl
			if( binder::is_bindable(RD) ){
				binder::BinderOP b = std::make_shared<binder::TypedefBinder>(T);
				context.add(b);
			}
		}
	    return true;
	}

	// virtual bool VisitNamedDecl(NamedDecl *record) {
	// 	errs() << "Visit NamedRecord: " << record->getQualifiedNameAsString() << "\n";
	//     return true;
	// }

	// virtual bool VisitFieldDecl(FieldDecl *record) {
	// 	errs() << "Visit FieldDecl: " << record->getQualifiedNameAsString() << "\n";
	// 	record->dump();
	//     return true;
	// }

	virtual bool VisitEnumDecl(EnumDecl *E)
	{
		if( E->isCXXInstanceMember() or E->isCXXClassMember() ) return true;

		binder::BinderOP b = std::make_shared<binder::EnumBinder>(E /*->getCanonicalDecl()*/);
		context.add(b);

		return true;
	}

	void generate(void) { context.generate(Config::get()); }

private:
	ASTContext *ast_context;
	Sema *sema = NULL;

	binder::Context context;
};


class BinderASTConsumer : public SemaConsumer
{
private:
	std::unique_ptr<BinderVisitor> visitor;

public:
	// override the constructor in order to pass CI
	explicit BinderASTConsumer(CompilerInstance *ci) : visitor(new BinderVisitor(ci)) {}

	void InitializeSema(Sema &sema) override { visitor->setSema(&sema); }
	void ForgetSema() override { visitor->setSema(NULL); }

	// override this to call our ExampleVisitor on the entire source file
	virtual void HandleTranslationUnit(ASTContext &context)
	{
		visitor->TraverseDecl(context.getTranslationUnitDecl());
		visitor->generate();
	}
};


class BinderFrontendAction : public ASTFrontendAction
{
public:
	virtual std::unique_ptr<clang::ASTConsumer> CreateASTConsumer(CompilerInstance &ci, StringRef file)
	{
		outs() << "Process input file " << file << "\n";
		return std::unique_ptr<ASTConsumer>(new BinderASTConsumer(&ci));
	}
};


int main(int argc, const char **argv)
{
#if( LLVM_VERSION_MAJOR < 6 )
	llvm::cl::SetVersionPrinter([]() { std::cout << "binder " << BINDER_VERSION_STRING << "\nLLVM " << LLVM_VERSION_MAJOR << "." << LLVM_VERSION_MINOR << "." << LLVM_VERSION_PATCH << "\n"; });
#else
	llvm::cl::SetVersionPrinter(
		[](llvm::raw_ostream &OS) { OS << "binder " << BINDER_VERSION_STRING << "\nLLVM " << LLVM_VERSION_MAJOR << "." << LLVM_VERSION_MINOR << "." << LLVM_VERSION_PATCH << "\n"; });
#endif
#if( LLVM_VERSION_MAJOR < 13 )
	CommonOptionsParser op(argc, argv, BinderToolCategory);
	ClangTool tool(op.getCompilations(), op.getSourcePathList());
	// outs() << "Root module: " << O_root_module << "\n";
	// for(auto &s : O_bind) outs() << "Binding: '" << s << "'\n";

	return tool.run(newFrontendActionFactory<BinderFrontendAction>().get());

#else
	// CommonOptionsParser op(argc, argv, BinderToolCategory);
	if( llvm::Expected< CommonOptionsParser > eop = CommonOptionsParser::create(argc, argv, BinderToolCategory) ) {
		ClangTool tool(eop->getCompilations(), eop->getSourcePathList());
		return tool.run(newFrontendActionFactory<BinderFrontendAction>().get());
	}
	else {
		auto errs = eop.takeError();
		llvm::logAllUnhandledErrors(std::move(errs), outs(), "\nErrors:\n");
		return 1;
	}
#endif
}
