#pragma once

namespace mole {

class IFileSystem;
class Logger;

/**
 * @brief Context for the operating system layer.
 */
struct OSContext {
  IFileSystem* file_system;
  Logger* logger;
};

} // mole
