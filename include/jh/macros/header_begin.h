/**
 * @copyright
 * Copyright 2025 JeongHan-Bae &lt;mastropseudo\@gmail.com&gt;
 * <br>
 * Licensed under the Apache License, Version 2.0 (the "License"); <br>
 * you may not use this file except in compliance with the License.<br>
 * You may obtain a copy of the License at<br>
 * <br>
 *     http://www.apache.org/licenses/LICENSE-2.0<br>
 * <br>
 * Unless required by applicable law or agreed to in writing, software<br>
 * distributed under the License is distributed on an "AS IS" BASIS,<br>
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.<br>
 * See the License for the specific language governing permissions and<br>
 * limitations under the License.<br>
 * <br>
 * Full license: <a href="https://github.com/JeongHan-Bae/JH-Toolkit?tab=Apache-2.0-1-ov-file#readme">GitHub</a>
 */
/**
 * @file header_begin.h
 * @brief Selects how a dual-mode header emits guarded definitions.
 * @author JeongHan-Bae <a href="mailto:mastropseudo&#64;gmail.com">&lt;mastropseudo\@gmail.com&gt;</a>
 *
 * Declare ordinary functions and concrete specializations before this include;
 * put guarded definitions after it and then include
 * <code>jh/macros/header_end.h</code>. Generic template definitions remain
 * visible outside the guarded block. This helper has no include guard because
 * each dual-mode header selects its own mode.
 *
 * Without a mode macro, guarded definitions are inline in the consuming
 * translation unit. <code>JH_HEADER_IMPL_BUILD</code> emits them for the
 * precompiled library, while <code>JH_HEADER_NO_IMPL</code> leaves their
 * declarations to be satisfied by that library.
 *
 * @see jh/macros/header_end.h
 */

// ====================================================
// Definition inference logic
// ====================================================
#if defined(JH_HEADER_IMPL_BUILD)
#  define JH_INTERNAL_SHOULD_DEFINE 1
#  define JH_INLINE
#elif defined(JH_HEADER_NO_IMPL)
#  define JH_INTERNAL_SHOULD_DEFINE 0
#  define JH_INLINE inline
#else
#  define JH_INTERNAL_SHOULD_DEFINE 1
#  define JH_INLINE inline
#endif // branches: implementation build, declaration-only, and header-only modes
