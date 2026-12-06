// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <string>
#include <functional>
#include <string_view>
using ToolLine=std::function<bool(std::string&)>;
using ToolEmit=std::function<void(std::string_view)>;
void validate_schema_stream(const ToolLine&,const std::string&);
void csv_import(const std::string&,char,const ToolEmit&);
void csv_export(const ToolLine&,char,const std::string&,const ToolEmit&);
void index_tool(const std::string&,const std::string&,const std::string&,long long);
