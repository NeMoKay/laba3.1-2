#pragma once

#include <string>
#include <fstream>
#include <stdexcept>
#include "Avl_tree.hpp"
#include "DynamicArray.hpp"


class VirtualFS{
public:
    struct FSNode{
        
        bool is_directory = false;
        std::string real_path;

        FSNode() = default;
        FSNode(bool is_directory, const std::string& real_path = "");
    };

private:

    AVLTree<std::string, FSNode> FS_tree;
    std::string now_path = "/";

    std::string make_full_path(const std::string& path) const;
    void create_node(const std::string& path, bool is_directory, const std::string& real_path = "");

public:
    VirtualFS();

    void mkdir(const std::string& path);

    void touch(const std::string& path);
    void touch(const std::string& path, const std::string& real_path);

    void rm(const std::string& path);
    void mv(const std::string& old_path, const std::string& new_path);
    DynamicArray<std::string> ls(const std::string& path = "") const;
    std::string cat(const std::string& path) const;
    void cd(const std::string& path);
    std::string pwd() const;

    FSNode get(const std::string& path) const;
    static std::string name_of(const std::string& path);
};


#include "impl/VirtualFS.tpp"
