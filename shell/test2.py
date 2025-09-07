import os
import signal
import time
from time import sleep
from codecs import decode
from psutil import Process
from shutil import rmtree
from socket import gethostname
from getpass import getuser
from pathlib import Path
from pexpect import spawn, TIMEOUT as PEXPECT_TIMEOUT, EOF

KILL_SIGNAL = 9
TIMEOUT = 5.0
CRLF = "\r\n"

class ShellTester:
    """Comprehensive tests for shell functionality and I/O format compliance"""
    
    def setup_method(self, test_method):
        if not os.path.exists('./shell.out'):
            raise FileNotFoundError(
                "shell.out not found. Please compile your shell using 'make all'"
            )
        
        self.test_dir = Path(".shell_test").resolve()
        if self.test_dir.exists():
            rmtree(self.test_dir, ignore_errors=True)
        os.mkdir(self.test_dir)
        self.original_dir = os.getcwd()
        shell_path = os.path.join(self.original_dir, 'shell.out')

        self.shell = spawn(shell_path, cwd=self.test_dir, timeout=TIMEOUT)
        self.proc = Process(pid=self.shell.pid)

        os.chdir(self.test_dir)
        
    def teardown_method(self, test_method):
        try:
            self.shell.kill(KILL_SIGNAL)
        except:
            pass
        
        os.chdir(self.original_dir)
        rmtree(self.test_dir, ignore_errors=True)
    
    def get_cwd(self):
        return self.proc.cwd()

    def assert_cwd(self, path: str | Path):
        if isinstance(path, Path):
            path = str(path.resolve())
        assert self.get_cwd() == path
    
    def _assert_prompt(self):
        sleep(0.001)
        current_path = self.get_cwd().replace(str(self.test_dir), '~')
        prompt = f"<{getuser()}@{gethostname()}:{current_path}> "
        self.shell.expect_exact(prompt, timeout=TIMEOUT)
    
    def _sort_listing(self, listing: list[str]):
        return sorted(listing, key=lambda x: x.lower())

    def assert_startup(self):
        self._assert_prompt()
    
    def run_cmd(self, cmd: str, expect_prompt=True) -> str:
        self.shell.sendline(cmd)
        if expect_prompt:
            self._assert_prompt()
        return decode(self.shell.before, "utf-8").replace(cmd+CRLF, "") # type: ignore

    def run_cmd_no_prompt(self, cmd: str) -> str:
        self.shell.sendline(cmd)
        return decode(self.shell.before, "utf-8") # type: ignore

class TestPartA(ShellTester):
    """Part A: Shell Input [65 points]"""
    
    def test_shell_prompt(self):
        """A.1: The Shell Prompt [10 points]"""
        self.assert_startup()
        
        # Test home directory replacement
        home = self.get_cwd()
        subdir = home / "subdir"
        subdir.mkdir()
        
        self.run_cmd(f"hop {subdir}")
        sleep(0.001)
        current_path = self.get_cwd().replace(str(self.test_dir), '~')
        prompt = f"<{getuser()}@{gethostname()}:{current_path}> "
        self.shell.expect_exact(prompt, timeout=TIMEOUT)

    def test_user_input(self):
        """A.2: User Input [5 points]"""
        self.assert_startup()
        
        self.run_cmd("Hi there guys!")
        self.run_cmd("This shell is cool!")
        self.run_cmd("")  # Empty input

    def test_input_parsing(self):
        """A.3: Input Parsing [50 points]"""
        self.assert_startup()

        # Valid commands
        self.run_cmd("Hi there guys!")
        self.run_cmd("cat meow.txt | meow; meow > meow.txt &")
        self.run_cmd("ls -la")
        self.run_cmd("echo hello > file.txt")
        self.run_cmd("cat < input.txt | grep pattern > output.txt")
        
        # Invalid commands
        invalid_commands = [
            "cat meow.txt | ; meow",
            "cat | |",
            "echo > > file.txt",
            "| cat",
            "; echo hello",
            "echo hello &;",
            "cat <",
            "echo >"
        ]
        
        for cmd in invalid_commands:
            output = self.run_cmd(cmd)
            assert "Invalid Syntax!" in output


class TestPartB(ShellTester):
    """Part B: Shell Intrinsics [70 points]"""
    
    def test_hop_command(self):
        """B.1: hop [20 points]"""
        self.assert_startup()

        home = self.get_cwd()
        
        # Test hop ~
        self.run_cmd("hop ~")
        self.assert_cwd(home)

        # Test hop ..
        parent = Path(home).parent
        self.run_cmd("hop ..")
        self.assert_cwd(parent)

        # Test hop -
        self.run_cmd("hop -")
        self.assert_cwd(home)

        # Test hop with relative path
        subdir = Path("testdir")
        subdir.mkdir()
        self.run_cmd("hop testdir")
        self.assert_cwd(home / "testdir")

        # Test hop with absolute path
        self.run_cmd(f"hop {home}")
        self.assert_cwd(home)

        # Test multiple hops
        self.run_cmd("hop .. .. .. .. ~ /")
        self.assert_cwd("/")

        # Test non-existent directory
        output = self.run_cmd("hop nonexistent")
        assert "No such directory!" in output

    def test_reveal_command(self):
        """B.2: reveal [20 points]"""
        self.assert_startup()

        # Create test directory structure
        testdir = Path("testdir")
        testdir.mkdir()
        (testdir / ".hidden").touch()
        (testdir / "visible.txt").touch()
        (testdir / "another.txt").touch()
        
        # Test basic reveal
        output = self.run_cmd("reveal testdir")
        files = output.strip().split()
        expected = sorted(["another.txt", "visible.txt"])
        assert files == expected

        # Test reveal -a (show hidden)
        output = self.run_cmd("reveal -a testdir")
        files = output.strip().split()
        expected = sorted([".hidden", "another.txt", "visible.txt"])
        assert files == expected

        # Test reveal -l (line by line)
        output = self.run_cmd("reveal -l testdir")
        lines = output.strip().split('\n')
        expected = sorted(["another.txt", "visible.txt"])
        assert lines == expected

        # Test reveal -la (both flags)
        output = self.run_cmd("reveal -la testdir")
        lines = output.strip().split('\n')
        expected = sorted([".hidden", "another.txt", "visible.txt"])
        assert lines == expected

        # Test multiple flag formats
        output = self.run_cmd("reveal -lalalalaaaalal -lalala -al testdir")
        lines = output.strip().split('\n')
        expected = sorted([".hidden", "another.txt", "visible.txt"])
        assert lines == expected

        # Test non-existent directory
        output = self.run_cmd("reveal nonexistent")
        assert "No such directory!" in output

        # Test too many arguments
        output = self.run_cmd("reveal arg1 arg2 arg3")
        assert "reveal: Invalid Syntax!" in output

    def test_log_command(self):
        """B.3: log [30 points]"""
        self.assert_startup()

        # Execute some commands to populate log
        self.run_cmd("reveal ~")
        self.run_cmd("hop ..")
        self.run_cmd("reveal")
        self.run_cmd("hop")

        # Test log display
        output = self.run_cmd("log")
        lines = output.strip().split('\n')
        expected_commands = ["reveal ~", "hop ..", "reveal", "hop"]
        assert lines == expected_commands

        # Test log execute
        output = self.run_cmd("log execute 2")
        # Should execute "hop .." which should show directory contents

        # Test log purge
        self.run_cmd("log purge")
        output = self.run_cmd("log")
        assert output.strip() == ""


class TestPartC(ShellTester):
    """Part C: File Redirection and Pipes [200 points]"""
    
    def test_command_execution(self):
        """C.1: Command Execution"""
        self.assert_startup()

        # Test basic command execution
        output = self.run_cmd("echo Hello World")
        assert "Hello World" in output

        # Test with arguments
        file = Path("test.txt")
        file.write_text("Hi there!")
        output = self.run_cmd("cat test.txt")
        assert "Hi there!" in output

    def test_input_redirection(self):
        """C.2: Input Redirection [50 points]"""
        self.assert_startup()

        # Create test file
        file = Path("input.txt")
        file.write_text("Hello from file!")

        # Test input redirection
        output = self.run_cmd("cat < input.txt")
        assert "Hello from file!" in output

        # Test non-existent file
        output = self.run_cmd("cat < nonexistent.txt")
        assert "No such file or directory" in output

        # Test multiple input redirections (last one wins)
        file2 = Path("input2.txt")
        file2.write_text("Second file content")
        output = self.run_cmd("cat < input.txt < input2.txt")
        assert "Second file content" in output

    def test_output_redirection(self):
        """C.3: Output Redirection [50 points]"""
        self.assert_startup()

        # Test > redirection
        self.run_cmd("echo Hello World > output.txt")
        file = Path("output.txt")
        assert file.read_text().strip() == "Hello World"

        # Test >> redirection
        self.run_cmd("echo Second Line >> output.txt")
        content = file.read_text().strip()
        assert "Hello World" in content and "Second Line" in content

        # Test overwrite with >
        self.run_cmd("echo New Content > output.txt")
        assert file.read_text().strip() == "New Content"

        # Test multiple output redirections (last one wins)
        self.run_cmd("echo Test > output1.txt > output2.txt")
        assert not Path("output1.txt").exists() or Path("output1.txt").stat().st_size == 0
        assert Path("output2.txt").read_text().strip() == "Test"

        # Test input and output together
        input_file = Path("input.txt")
        input_file.write_text("Input content")
        self.run_cmd("cat < input.txt > combined.txt")
        assert Path("combined.txt").read_text().strip() == "Input content"

    def test_command_piping(self):
        """C.4: Command Piping [100 points]"""
        self.assert_startup()

        # Test simple pipe
        output = self.run_cmd("echo Hello | cat")
        assert "Hello" in output

        # Test multiple pipes
        output = self.run_cmd("echo Hello World | wc | cat")
        # wc should count words, lines, characters

        # Test pipes with redirection
        self.run_cmd("echo Hello World | cat > piped.txt")
        file = Path("piped.txt")
        assert "Hello World" in file.read_text()

        # Test input redirection with pipes
        input_file = Path("pipe_input.txt")
        input_file.write_text("Line 1\nLine 2\nLine 3")
        self.run_cmd("cat < pipe_input.txt | wc > pipe_output.txt")
        output_file = Path("pipe_output.txt")
        assert output_file.exists()


class TestPartD(ShellTester):
    """Part D: Sequential and Background Execution [200 points]"""
    
    def test_sequential_execution(self):
        """D.1: Sequential Execution [100 points]"""
        self.assert_startup()

        # Test basic sequential execution
        output = self.run_cmd("echo First ; echo Second ; echo Third")
        assert "First" in output and "Second" in output and "Third" in output

        # Test with file operations
        self.run_cmd("echo Hello > file1.txt ; echo World > file2.txt ; cat file1.txt file2.txt")
        assert Path("file1.txt").exists() and Path("file2.txt").exists()

        # Test that commands execute in order
        self.run_cmd("echo Start > seq.txt ; echo Middle >> seq.txt ; echo End >> seq.txt")
        content = Path("seq.txt").read_text()
        lines = content.strip().split('\n')
        assert lines == ["Start", "Middle", "End"]

    def test_background_execution(self):
        """D.2: Background Execution [100 points]"""
        self.assert_startup()

        # Test background command
        output = self.run_cmd("sleep 1 &", expect_prompt=False)
        # Should immediately return to prompt and show job info
        self._assert_prompt()
        
        # The output should contain job number and PID
        assert "[" in output and "]" in output

        # Test that shell doesn't wait for background process
        start_time = time.time()
        self.run_cmd("echo Hello")
        end_time = time.time()
        assert (end_time - start_time) < 0.5  # Should be immediate

        # Wait for background process to complete and check status
        time.sleep(2)
        self.run_cmd("echo test")  # Trigger check for completed processes


class TestPartE(ShellTester):
    """Part E: Exotic Shell Intrinsics [110 points]"""
    
    def test_activities_command(self):
        """E.1: activities [20 points]"""
        self.assert_startup()

        # Start some background processes
        self.run_cmd("sleep 10 &")
        self.run_cmd("sleep 15 &")
        
        # Test activities command
        output = self.run_cmd("activities")
        assert "sleep" in output
        assert "Running" in output

    def test_ping_command(self):
        """E.2: ping [20 points]"""
        self.assert_startup()

        # Start a background process
        output = self.run_cmd("sleep 30 &")
        
        # Extract PID (this is a simplified approach)
        import re
        pid_match = re.search(r'\[(\d+)\]\s+(\d+)', output)
        if pid_match:
            pid = pid_match.group(2)
            
            # Test ping command
            output = self.run_cmd(f"ping {pid} 19")
            assert f"Sent signal 19 to process with pid {pid}" in output

        # Test non-existent process
        output = self.run_cmd("ping 999999 9")
        assert "No such process found" in output

    def test_signal_handling(self):
        """E.3: Ctrl-C, Ctrl-D and Ctrl-Z [30 points]"""
        self.assert_startup()

        # Test Ctrl-C (this is complex to test automatically)
        # Would need to send SIGINT and verify behavior
        
        # Test Ctrl-D (EOF)
        try:
            self.shell.sendeof()
            self.shell.expect(EOF, timeout=TIMEOUT)
            # Shell should exit gracefully
        except:
            pass

    def test_fg_bg_commands(self):
        """E.4: fg and bg [40 points]"""
        self.assert_startup()

        # Start a process that can be stopped
        self.shell.sendline("sleep 30")
        time.sleep(0.1)
        
        # Send Ctrl-Z to stop it
        self.shell.send('\x1a')  # Ctrl-Z
        time.sleep(0.1)
        self._assert_prompt()
        
        # Test bg command
        output = self.run_cmd("bg")
        assert "&" in output

        # Test fg command  
        self.shell.sendline("fg")
        time.sleep(0.1)
        
        # Send Ctrl-C to kill the foreground process
        self.shell.send('\x03')  # Ctrl-C
        time.sleep(0.1)
        self._assert_prompt()


class TestIntegration(ShellTester):
    """Integration tests combining multiple features"""
    
    def test_complex_pipeline(self):
        """Test complex command with multiple features"""
        self.assert_startup()

        # Create test files
        Path("data1.txt").write_text("apple\nbanana\ncherry")
        Path("data2.txt").write_text("date\negg\nfig")

        # Complex pipeline with redirection
        self.run_cmd("cat data1.txt data2.txt | sort | head -3 > sorted.txt")
        
        content = Path("sorted.txt").read_text().strip().split('\n')
        expected = sorted(["apple", "banana", "cherry", "date", "egg", "fig"])[:3]
        assert content == expected

    def test_background_with_sequential(self):
        """Test background execution with sequential commands"""
        self.assert_startup()

        # This should run sleep in background, then execute echo immediately
        start_time = time.time()
        output = self.run_cmd("sleep 5 & echo Done")
        end_time = time.time()
        
        assert "Done" in output
        assert (end_time - start_time) < 2  # Should be quick

    def test_comprehensive_parsing(self):
        """Test edge cases in parsing"""
        self.assert_startup()

        # Test various whitespace handling
        self.run_cmd("echo    hello   |   cat   >   output.txt   ")
        assert Path("output.txt").exists()

        # Test empty commands in sequence
        output = self.run_cmd(" ; echo hello ; ")
        assert "hello" in output

    def test_error_handling(self):
        """Test various error conditions"""
        self.assert_startup()

        # Non-existent command
        output = self.run_cmd("nonexistentcommand")
        # Should handle gracefully

        # Invalid file operations
        output = self.run_cmd("cat < nonexistent | sort > /dev/null")
        # Should handle missing input file

        # Invalid directory operations
        output = self.run_cmd("hop /nonexistent/path")
        assert "No such directory!" in output


if __name__ == "__main__":
    # Simple test runner
    import inspect
    
    test_classes = [TestPartA, TestPartB, TestPartC, TestPartD, TestPartE, TestIntegration]
    
    for test_class in test_classes:
        print(f"\n=== Running {test_class.__name__} ===")
        
        for name, method in inspect.getmembers(test_class, predicate=inspect.isfunction):
            if name.startswith('test_'):
                print(f"Running {name}...")
                tester = test_class()
                try:
                    tester.setup_method(method)
                    method(tester)
                    print(f"  ✓ {name} passed")
                except Exception as e:
                    print(f"  ✗ {name} failed: {e}")
                finally:
                    tester.teardown_method(method)