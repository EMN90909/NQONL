// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <functional>
#include <string>
#include <string_view>
using NqsvLine=std::function<bool(std::string&)>;
using NqsvEmit=std::function<void(std::string_view)>;
void nqsv_text_decode(const NqsvLine&,const NqsvEmit&);
void nqsv_packed_decode(const std::string&,const NqsvEmit&);
void nqsv_encode(const NqsvLine&,const NqsvEmit&,const std::string& schema_path,bool packed);
