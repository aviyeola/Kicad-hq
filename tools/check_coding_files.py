import argparse
import subprocess
import sys
import os


# 假如本地跑不通，可能是系统或者py解释器没有添加环境变量，就手动添加或修改这两个环境变量到 python的PATH
os.environ['PATH'] = r"C:\Program Files\Git\cmd;" + os.environ['PATH']
os.environ['PATH'] = r"C:\Program Files\LLVM\bin;" + os.environ['PATH']



def run_command(command):
    # git_path = r"C:\Program Files\Git\cmd\git.exe"  # 请根据实际安装路径调整
    # full_command = command.replace("git ", f'"{git_path}" ', 1)
    print("完整的执行文件路径和参数:", command)
    process = subprocess.Popen(command, stdout=subprocess.PIPE, stderr=subprocess.PIPE, shell=True)
    output, error = process.communicate()
    
    def safe_decode(data):
        try:
            return data.decode('utf-8').strip()
        except UnicodeDecodeError:
            return data.decode('gbk', errors='ignore').strip()
    
    return safe_decode(output), safe_decode(error), process.returncode

def main():
    parser = argparse.ArgumentParser(description='Check and fix formatting in KiCad source files.')
    parser.add_argument('--diff', action='store_true', help='Only show proposed changes, do not format files')
    parser.add_argument('--cached', action='store_true', help='Re-format changes currently staged for commit (default)')
    parser.add_argument('--amend', action='store_true', help='Re-format changes made in the previous commit')
    parser.add_argument('--commit', metavar='<commit-rev>', help='Re-format changes made since commit-rev')
    parser.add_argument('--ci', action='store_true', help='Run in CI mode to return non-zero when there are formatting errors')
    
    args = parser.parse_args()

    format_attribute = "format.clang-format-kicad"
    format_commit = 'HEAD'
    
    if args.commit:
        git_list_files = f"git diff-tree --diff-filter=ACM --name-only HEAD {args.commit} -r --no-commit-id"
        format_commit = args.commit
    elif args.amend:
        git_list_files = 'git diff-tree --diff-filter=ACM --name-only HEAD -r --no-commit-id'
        format_commit = 'HEAD^'
    else:  # cached (default)
        git_list_files = 'git diff-index --diff-filter=ACM --name-only HEAD --cached'

    print("执行的 git 命令:", git_list_files)
    files_output, error, returncode = run_command(git_list_files)
    print("git 命令输出:", files_output)
    print("git 命令错误:", error)
    print("git 命令返回码:", returncode)

    files = files_output.split('\n') if files_output else []
    print("检测到的文件:", files)
    
    git_clang_format_script = r"C:\Program Files\LLVM\bin\git-clang-format"
    python_exe = sys.executable  # 获取当前 Python 解释器的路径

    if args.diff:
        format_command = f'"{python_exe}" "{git_clang_format_script}" --diff {format_commit}'
    else:
        format_command = f'"{python_exe}" "{git_clang_format_script}" {format_commit}'


    # 当获取不到以下指令时，直接跑上述的LLVM下的python脚本'git-clang-format'
    # if args.diff:
    #     format_command = f"git clang-format --diff {format_commit}"
    # else:
    #     format_command = f"git clang-format {format_commit}"

    print("执行的格式化命令:", format_command)
    
    formatted_files = []
    for file in files:
        attr_command = f"git check-attr {format_attribute} {file}"
        print("执行的属性检查命令:", attr_command)
        attr_output, attr_error, attr_returncode = run_command(attr_command)
        print(f"文件 {file} 的属性输出:", attr_output)
        print(f"文件 {file} 的属性错误:", attr_error)
        print(f"文件 {file} 的属性返回码:", attr_returncode)
        if ": set" in attr_output:
            formatted_files.append(file)

    print("需要格式化的文件:", formatted_files)

    if formatted_files:
        for file in formatted_files:
            full_command = f"{format_command} {file}"
            print("完整的格式化命令:", full_command)
            format_results, format_error, format_returncode = run_command(full_command)
            print(f"文件 {file} 的格式化命令输出:", format_results)
            print(f"文件 {file} 的格式化命令错误:", format_error)
            print(f"文件 {file} 的格式化命令返回码:", format_returncode)

        if args.ci:
            if "no modified files to format" in format_results or "clang-format did not modify any files" in format_results:
                sys.exit(0)
            else:
                sys.exit(1)
    else:
        print("No files to format.")

if __name__ == "__main__":
    main()