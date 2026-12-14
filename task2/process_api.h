#pragma once

// Единая точка подключения Boost.Asio и Boost.Process v2.
// До Boost 1.89 Process v2 подключается через <boost/process/v2.hpp>,
// начиная с 1.89 v2 стал основным и лежит в <boost/process.hpp>.
#include <boost/asio.hpp>

#if __has_include(<boost/process/v2.hpp>)
#include <boost/process/v2.hpp>
#else
#include <boost/process.hpp>
#endif

namespace asio = boost::asio;
namespace bp = boost::process::v2;
