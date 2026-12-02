//===--- EmbeddedTpcHeaders.cpp -------------------------------------------===//
//
//                     The LLVM Compiler Infrastructure
//
//===----------------------------------------------------------------------===//
//
//  This file contains content of embedded headers.
//
//===----------------------------------------------------------------------===//

#include "clang/Basic/FileEntry.h"
#include "clang/Basic/FileManager.h"
#include "clang/Basic/TargetOptions.h"
#include "clang/Frontend/CompilerInstance.h"
#include "clang/Frontend/CompilerInvocation.h"
#include "llvm/ADT/STLExtras.h"
#include "llvm/TargetParser/Triple.h"
#include <memory>
using namespace clang;
using namespace llvm;

#define DEBUG_TYPE "tpclib"

static const char ContentOf_tpcdefs[] = {
#include "tpc-defs.h.inc"
  '\0'
};

static MemoryBuffer *BufferOf_tpc_defs
    = MemoryBuffer::getMemBuffer(ContentOf_tpcdefs, "tpc-defs.h").release();

static const char ContentOf_reduction[] = {
#include "tpc-reduction_functions_core.h.inc"
  '\0'
};

static MemoryBuffer *BufferOf_reduction
    = MemoryBuffer::getMemBuffer(ContentOf_reduction, "tpc-reduction_functions_core.h").release();

static const char ContentOf_tpc_special[] = {
#include "tpc-special.h.inc"
  '\0'
};

static MemoryBuffer *BufferOf_tpc_special
    = MemoryBuffer::getMemBuffer(ContentOf_tpc_special, "tpc-special.h").release();

// The function libraries that tpc-special.h includes.
static const char ContentOf_tpc_lane[] = {
#include "tpc-lane.h.inc"
  '\0'
};

static MemoryBuffer *BufferOf_tpc_lane
    = MemoryBuffer::getMemBuffer(ContentOf_tpc_lane, "tpc-lane.h").release();

static const char ContentOf_tpc_reduce[] = {
#include "tpc-reduce.h.inc"
  '\0'
};

static MemoryBuffer *BufferOf_tpc_reduce
    = MemoryBuffer::getMemBuffer(ContentOf_tpc_reduce, "tpc-reduce.h").release();

static const char ContentOf_tpc_descriptor[] = {
#include "tpc-descriptor.h.inc"
  '\0'
};

static MemoryBuffer *BufferOf_tpc_descriptor
    = MemoryBuffer::getMemBuffer(ContentOf_tpc_descriptor, "tpc-descriptor.h").release();

static const char ContentOf_tpc_random[] = {
#include "tpc-random.h.inc"
  '\0'
};

static MemoryBuffer *BufferOf_tpc_random
    = MemoryBuffer::getMemBuffer(ContentOf_tpc_random, "tpc-random.h").release();

static const char ContentOf_tpc_math_exp[] = {
#include "tpc-math-exp.h.inc"
  '\0'
};

static MemoryBuffer *BufferOf_tpc_math_exp
    = MemoryBuffer::getMemBuffer(ContentOf_tpc_math_exp, "tpc-math-exp.h").release();

static const char ContentOf_tpc_math[] = {
#include "tpc-math.h.inc"
  '\0'
};

static MemoryBuffer *BufferOf_tpc_math
    = MemoryBuffer::getMemBuffer(ContentOf_tpc_math, "tpc-math.h").release();

static const char ContentOf_tpc_int64[] = {
#include "tpc-int64.h.inc"
  '\0'
};

static MemoryBuffer *BufferOf_tpc_int64
    = MemoryBuffer::getMemBuffer(ContentOf_tpc_int64, "tpc-int64.h").release();

static const CompilerInvocation::EmbeddedFile EmbeddedFiles[] = {
  CompilerInvocation::EmbeddedFile { "tpc-defs.h", BufferOf_tpc_defs },
  CompilerInvocation::EmbeddedFile { "tpc-reduction_functions_core.h", BufferOf_reduction },
  CompilerInvocation::EmbeddedFile { "tpc-special.h", BufferOf_tpc_special },
  CompilerInvocation::EmbeddedFile { "tpc-lane.h", BufferOf_tpc_lane, false },
  CompilerInvocation::EmbeddedFile { "tpc-reduce.h", BufferOf_tpc_reduce, false },
  CompilerInvocation::EmbeddedFile { "tpc-descriptor.h", BufferOf_tpc_descriptor, false },
  CompilerInvocation::EmbeddedFile { "tpc-random.h", BufferOf_tpc_random, false },
  CompilerInvocation::EmbeddedFile { "tpc-math-exp.h", BufferOf_tpc_math_exp, false },
  CompilerInvocation::EmbeddedFile { "tpc-math.h", BufferOf_tpc_math, false },
  CompilerInvocation::EmbeddedFile { "tpc-int64.h", BufferOf_tpc_int64, false }
};

ArrayRef<CompilerInvocation::EmbeddedFile> CompilerInvocation::getEmbeddedFiles() {
  return ArrayRef<CompilerInvocation::EmbeddedFile>(
      EmbeddedFiles, std::size(EmbeddedFiles));
}


// Embedded IR libraries.
static const char Content_library_goya[] = {
#include "goya.bc.inc"
  '\0'
};
static const char Content_library_gaudi[] = {
#include "gaudi.bc.inc"
  '\0'
};
static const char Content_library_gaudib[] = {
#include "gaudib.bc.inc"
  '\0'
};
static const char Content_library_greco[] = {
#include "greco.bc.inc"
  '\0'
};
static const char Content_library_gaudi2[] = {
#include "gaudi2.bc.inc"
  '\0'
};
static const char Content_library_doron1[] = {
#include "doron1.bc.inc"
  '\0'
};

void clang::registerEmbeddedLibraries(llvm::vfs::InMemoryFileSystem &FS, CompilerInstance &CI) {
  CompilerInvocation &Invocation = CI.getInvocation();
  if (!Invocation.getLangOpts().CompileForLibrary) {
    if (Triple(Invocation.getTargetOpts().Triple).getArch() == Triple::ArchType::tpc) {
      StringRef StaticContent;
      StringRef BitcodeName;
      if (Invocation.getTargetOpts().CPU == "goya") {
        StaticContent = StringRef(Content_library_goya, sizeof(Content_library_goya) - 1);
        BitcodeName = "goya.bc";
      } else if (Invocation.getTargetOpts().CPU == "gaudi") {
        StaticContent = StringRef(Content_library_gaudi, sizeof(Content_library_gaudi) - 1);
        BitcodeName = "gaudi.bc";
      } else if (Invocation.getTargetOpts().CPU == "gaudib") {
        StaticContent = StringRef(Content_library_gaudib, sizeof(Content_library_gaudib) - 1);
        BitcodeName = "gaudib.bc";
      } else if (Invocation.getTargetOpts().CPU == "greco") {
        StaticContent = StringRef(Content_library_greco, sizeof(Content_library_greco) - 1);
        BitcodeName = "greco.bc";
      } else if (Invocation.getTargetOpts().CPU == "gaudi2") {
        StaticContent = StringRef(Content_library_gaudi2, sizeof(Content_library_gaudi2) - 1);
        BitcodeName = "gaudi2.bc";
      } else if (Invocation.getTargetOpts().CPU == "doron1") {
        StaticContent = StringRef(Content_library_doron1, sizeof(Content_library_doron1) - 1);
        BitcodeName = "doron1.bc";
      }
//      if (StaticContent.empty()) {
//        LLVM_DEBUG(dbgs() << "No IR embedded library files were used\n");
//        return;
//      }
      LLVM_DEBUG(dbgs() << "Bitcode library '" << BitcodeName << "' was used");

      std::unique_ptr<llvm::MemoryBuffer> Buffer;
      Buffer = llvm::MemoryBuffer::getMemBuffer(StaticContent, BitcodeName, false);

      SmallString<256> LibraryPath = StringRef(Invocation.getHeaderSearchOpts().ResourceDir);
      llvm::sys::path::append(LibraryPath, "lib");
      llvm::sys::path::append(LibraryPath, Buffer->getBufferIdentifier());
      FS.addFile(LibraryPath, 0, std::move(Buffer));
    }
  }
}
