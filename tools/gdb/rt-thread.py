#!/usr/bin/env python3

"""
note: tested pass at gdb13.2 (with python 3.11 integrated), as possible keep same version
"""

import abc
import argparse
import ast
import atexit
import binascii
import codecs
import collections
import configparser
import ctypes
import enum
import functools
import hashlib
import importlib
import importlib.util
import inspect
import itertools
import json
import os
import pathlib
import platform
import re
import shutil
import site
import socket
import string
import struct
import subprocess
import sys
import tempfile
import time
import traceback
import warnings

import gdb
# from gdb.printing import PrettyPrinter, register_pretty_printer

sys.path.append(os.path.dirname(__file__))
from tools import *

# import sys
# import rtthread

MAX_LIST_LEN = 128  # Used to prevent infinite loops in case of list corruption

# TODO: rt-thread object dump use united entrance
rtthread_obj_type = {
    0x00: 'Null',
    0x01: 'Thread',
    0x02: 'Semaphore',
    0x03: 'Mutex',
    0x04: 'Event',
    0x05: 'Mailbox',
    0x06: 'MessageQueue',
    0x07: 'MemHeap',
    0x08: 'Mempool',
    0x09: 'Device',
    0x0a: 'Timer',
    0x0b: 'Module',
    0x0c: 'Memory',
    0x0d: 'Channel',
    0x0e: 'Custom',
    0x0f: 'Unknown',
    0x80: 'Static'
}

thread_sched_stat = {
    0x00: 'init',
    0x01: 'close',
    0x02: 'ready',
    0x04: 'suspend',
    0x03: 'running'
}

# rt-thread macros
RT_THREAD_INIT = (0x00, 'init')
RT_THREAD_READY = (0x01, 'ready')
RT_THREAD_SUSPEND = (0x02, 'suspend')
RT_THREAD_RUNNING = (0x03, 'runnig')
RT_THREAD_CLOSE = (0x04, 'close')
RT_THREAD_BLOCK = (0x02, 'block')

RT_TIMER_DEACTIVED = (0, 'deactived')
RT_TIMER_ACTIVED = (0x01, 'actived')
RT_TIMER_ONESHOT = (0, 'oneshot')
RT_TIMER_PERRIODIC = (0x02, 'periodic')
RT_TIMER_HARD = (0, 'hard')
RT_TIMER_SOFT = (0x04, 'soft')

thread_sched_stat_mask = 0x07

class FlagsBits:
    def __init__(self, val, flags_dict):
        self.flags = flags_dict
        self.val = val

    def is_set(self, bit_mask):
        return bool(self.val & bit_mask)

    def set_bit(self, bit_mask):
        self.val |= bit_mask
        return self.val

    def clear_bit(self, bit_mask):
        self.val &= ~bit_mask
        return self.val

    def toggle_bit(self, bit_mask):
        self.val ^= bit_mask
        return self.val

    def __str__(self):
        sched_stat = self.val.format_string(format='x') & thread_sched_stat_mask
        return self.flag.get(stat, 'unknow')

    def __repr__(self):
        return f'{bin(self.val)}'

    def display_hint(self):
        return 'array'

class ObjectPrettyPrinter(object):
    """print a rt_object"""
    def __init__(self, val):
        self.val = val
    def to_string(self):
        return self.val.format_string(pretty_structs=True, max_depth=1)


class TimerPrettyPrinter(object):
    """print a rt_timer structure"""
    def __init__(self, val):
        self.val = val

    def is_soft(self):
        stat = int(self.val['parent']['flag'])
        if stat & RT_TIMER_SOFT[0]:
            return RT_TIMER_SOFT[1]
        else:
            return RT_TIMER_HARD[1]

    def is_cycle(self):
        stat = int(self.val['parent']['flag'])
        if stat & RT_TIMER_PERRIODIC[0]:
            return RT_TIMER_PERRIODIC[1]
        else:
            return RT_TIMER_ONESHOT[1]

    def is_active(self):
        stat = int(self.val['parent']['flag'])
        if stat & RT_TIMER_ACTIVED[0]:
            return RT_TIMER_ACTIVED[1]
        else:
            return RT_TIMER_DEACTIVED[1]
    def get_type(self):
        stat = int(self.val['mask'])
        if stat == 0:
            return self.is_soft()
        else:
            return 'rtc'

    def to_string(self):
        # if timer->parent->next == timer->parent->prev, the timer is deactived?
        return (
            "parent_thread = {par}, type = {type}, active = {active}, timeout_func = {t_func}, "
            "init_time = {i_time}, exp_time = {e_time}, periodic = {period}".format(
                par=self.val["parent"]["name"].string(),
                type=self.get_type(),
                active=self.is_active(),
                t_func=self.val["timeout_func"].format_string(symbols=True),
                i_time=self.val["init_time"].format_string(format="u"),
                e_time=self.val["exp_time"].format_string(format="u"),
                period=self.is_cycle(),
            )
        )


# TODO: expand to print all linked list and skip list
class LinkedListPrettyPrinter(object):

    def __init__(self, val):
        self.val = val

    def to_string(self):
        return f'rt_timer_list = {self.val.address}'

    def display_hint(self):
        return 'array'

    def children(self):
        timer_ptr_type = gdb.lookup_type('struct rt_timer').pointer()
        result = []
        node_num = 0
        skip_list_head = self.val

        # NOTE: Type.is_array_like not exist for c language
        # NOTE: Type.target() not exist for c language
        node_ptr = skip_list_head

        while 1:
            timer_address = container_of(node_ptr.address, 'struct rt_timer', 'row')
            try:
                timer = gdb.parse_and_eval(str(timer_address)).cast(timer_ptr_type)
            except gdb.MemoryError:
                print('interate to a invalid address, timer list may corrupted')
                break
            result.append(('[%2u]' % node_num, timer.dereference()))
            # NOTE: need dereference first because cache
            node_ptr = node_ptr['next'].dereference()
            node_num += 1
            if node_ptr.address == skip_list_head.address or node_num > MAX_LIST_LEN:
                break
        return result

class ThreadPrettyPrinter(object):
    def __init__(self, val):
        self.val = val

    def calculate_stack_used(self):
        inferior =  gdb.selected_inferior()
        address = int(self.val['stack_addr'])
        size = int(self.val['stack_size'])
        try:
            mem = inferior.read_memory(address, size)
        except gdb.MemoryError as e:
            gdb.write("unable to read memort at 0x{:x}: {}".format(address, str(e)))
            return None
        return str((size - mem.tobytes().count(b'#')) * 100 // size) + '%'

    def get_thread_status(self):
        stat = int(self.val['stat'])
        if stat == RT_THREAD_INIT[0]:
            return RT_THREAD_INIT[1]
        elif stat == RT_THREAD_READY[0]:
            return RT_THREAD_READY[1]
        elif stat == RT_THREAD_RUNNING[0]:
            return RT_THREAD_RUNNING[1]
        elif stat == RT_THREAD_CLOSE[0]:
            return RT_THREAD_CLOSE[1]
        elif stat & RT_THREAD_BLOCK[0] == RT_THREAD_BLOCK[0]:
            return RT_THREAD_BLOCK[1]
        else:
            return 'unknow'

    def get_thread_sp(self):
        # rt-thread always set stack_addr to stack low address boundary
        return hex(int(self.val['stack_size']) + int(self.val['stack_addr']) - int(self.val['sp']))

    # TODO: consider stack upword
    def to_string(self):
        return ('name = {name}, sp = {sp}, entry = {entry}, stack_addr = {s_addr}, '
                'stack_size = {s_size}, max_used = {used}, stat = {stat}, '
                'prio = {n_prio}, init_time = {i_tick}, left_tick = {r_tick}'
                .format(name=self.val['name'].string(),
                    sp=self.get_thread_sp(),
                    entry=self.val['entry'].format_string(symbols=True),
                    s_addr=self.val['stack_addr'].format_string(address=True),
                    s_size=self.val['stack_size'].format_string(format='u'),
                    used = self.calculate_stack_used(),
                    stat = self.get_thread_status(),
                    n_prio=self.val['current_priority'].format_string(format='u'),
                    i_tick=self.val['init_tick'].format_string(format='u'),
                    r_tick=self.val['remaining_tick'].format_string(format='u')))

class SemaphorePrettyPrinter(object):
    def __init__(self, val):
        self.val = val

    def to_string(self):
        return 'name = {name}, value = {val}'.format(
            name=self.val['parent']['name'].string(), val=self.val['value'].format_string(format='u')
        )


class ThreadDumpCmd(gdb.Command):
    """print all thread in a nice format"""

    def __init__(self):
        super().__init__(
            'thread_dump', gdb.COMMAND_USER
        )

    @classmethod
    def __thread_list_iter(cls):
        """walk through the thread list"""
        thread_ptr_type = gdb.lookup_type('struct rt_thread').pointer()

        result = []

        # TODO: define tr-thread object type dict
        thread_obj_info = gdb.parse_and_eval('rt_object_get_information(1)')
        object_list_head = thread_obj_info.dereference()['object_list']
        suspend_list_head = object_list_head
        suspend_node = object_list_head['next'].dereference()
        while suspend_node != suspend_list_head:
            thread_address = container_of(suspend_node.address, 'struct rt_object', 'list')
            try:
                thread = gdb.parse_and_eval(str(thread_address)).cast(thread_ptr_type)
            except gdb.MemoryError:
                print('interate to a invalid address, thread list may corrupted')
                break
            result.append(thread.dereference())
            suspend_node = suspend_node['next'].dereference()

        return result

    def complete(self, text, word):
        # We expect the argument passed to be a symbol so fallback to the
        # internal tab-completion handler for symbols
        return gdb.COMPLETE_NONE

    def invoke(self, args, from_tty):
        for value in self.__thread_list_iter():
            print(value)


class TimerDumpCmd(gdb.Command):
    """prints all rt_timer in a nice format"""

    def __init__(self):
        super().__init__(
            'timer_dump', gdb.COMMAND_USER
        )

    def __timer_list_iter(self, val):
        """
        Walk through the rt_timer list.
        We will simply follow the 'next' pointers until we encounter NULL
        """
        timer_ptr_type = gdb.lookup_type('struct rt_timer').pointer()

        result = []

        timer_obj_info = gdb.parse_and_eval('rt_object_get_information(10)')
        object_list_head = timer_obj_info.dereference()['object_list']
        timer_list_head = object_list_head
        timer_node = object_list_head['next'].dereference()
        while timer_node != timer_list_head:
            object_address = container_of(timer_node.address, 'struct rt_object', 'list')
            timer_address = container_of(object_address, 'struct rt_timer', 'parent')
            try:
                timer = gdb.parse_and_eval(str(timer_address)).cast(timer_ptr_type)
            except gdb.MemoryError:
                print('interate to a invalid address, timer list may corrupted')
                break
            result.append(timer.dereference())
            timer_node = timer_node['next'].dereference()

        return result

    def complete(self, text, word):
        return gdb.COMPLETE_NONE

    def invoke(self, args, from_tty):
        for value in self.__timer_list_iter(self):
            print(value)


class SemaphoreDumpCmd(gdb.Command):
    """prints all rt_timer in a nice format"""

    def __init__(self):
        super().__init__(
            'sem_dump', gdb.COMMAND_USER
        )

    def __sem_list_iter(self, val):
        """
        Walk through the rt_timer list.
        We will simply follow the 'next' pointers until we encounter head
        """
        semaphore_ptr_type = gdb.lookup_type('struct rt_semaphore').pointer()

        result = []

        thread_obj_info = gdb.parse_and_eval('rt_object_get_information(10)')
        object_list_head = thread_obj_info.dereference()['object_list']
        timer_list_head = object_list_head
        timer_node = object_list_head['next'].dereference()
        while timer_node != timer_list_head:
            object_address = container_of(timer_node.address, 'struct rt_object', 'list')
            timer_address = container_of(object_address, 'struct rt_timer', 'parent')
            try:
                timer = gdb.parse_and_eval(str(timer_address)).cast(timer_ptr_type)
            except gdb.MemoryError:
                print('interate to a invalid address, timer list may corrupted')
                break
            result.append(timer.dereference())
            timer_node = timer_node['next'].dereference()

        return result

    def complete(self, text, word):
        return gdb.COMPLETE_NONE

    def invoke(self, args, from_tty):
        for value in self.__timer_list_iter(self):
            print(value)

def gef_pystring(x: bytes) -> str:
    """Returns a sanitized version as string of the bytes list given in input."""
    res = str(x, encoding='utf-8')
    substs = [
        ('\n', '\\n'),
        ('\r', '\\r'),
        ('\t', '\\t'),
        ('\v', '\\v'),
        ('\b', '\\b'),
    ]
    for _x, _y in substs: res = res.replace(_x, _y)
    return res

if __name__ == '__main__':
    if sys.version_info[0] == 2:
        err('GDB+Python2 not supported')
        exit(1)

    try:
        pyenv = shutil.which('pyenv')
        if pyenv is not None:
            pyenv_root = gef_pystring(subprocess.check_output([pyenv, 'root']).strip())
            pyenv_version = gef_pystring(subprocess.check_output([pyenv, 'version-name']).strip())
            site_packages_dir = (
                pathlib.Path(pyenv_root)
                / f'versions/{pyenv_version}/lib/python{pathlib.Path(pyenv_version).stem}/site-packages'
            )
            assert site_packages_dir.is_dir()
            site.addsitedir(str(site_packages_dir.absolute()))
    except FileNotFoundError:
        pass

    # When using a Python virtual environment, GDB still loads the system-installed Python
    # so GEF doesn't load site-packages dir from environment
    # In order to fix it, from the shell with venv activated we run the python binary,
    # take and parse its path, add the path to the current python process using sys.path.extend
    PYTHONBIN = shutil.which('python3')
    PREFIX = gef_pystring(subprocess.check_output([PYTHONBIN, '-c', 'import os, sys;print((sys.prefix))'])).strip('\\n')
    if PREFIX != sys.base_prefix:
        SITE_PACKAGES_DIRS = (
            subprocess.check_output([PYTHONBIN, '-c', 'import os, sys;print(os.linesep.join(sys.path).strip())'])
            .decode('utf-8')
            .split()
        )
        sys.path.extend(SITE_PACKAGES_DIRS)

    # setup config
    gdb_initial_settings = (
        'set confirm off',
        'set verbose off',
        'set pagination off',
        # TODO: max-depth configurable
        # 'set print max-depth 3',
        'set print elements 0',
        'set history save on',
        f"set history filename {os.getenv('GDBHISTFILE', '~/.gdb_history')}",
        # 'set output-radix 0x10',
        'set print pretty on',
        'set disassembly-flavor intel',
        'handle SIGALRM print nopass',
        # set only under debug mode
        'set python print-stack full'
    )

    for cmd in gdb_initial_settings:
        try:
            gdb.execute(cmd)
        except gdb.error:
            pass

def build_regex_match_pretty_printer():
    """register printer print, replace default printer"""
    pp = gdb.printing.RegexpCollectionPrettyPrinter('rtthread')
    pp.add_printer('linked_list', '^rt_list_node *$', LinkedListPrettyPrinter)
    pp.add_printer('rt_timer', '^rt_timer$', TimerPrettyPrinter)
    pp.add_printer('rt_thread', '^rt_thread$', ThreadPrettyPrinter)
    return pp

# gdb.pretty_printers.append(thread_stat_lookup)
gdb.printing.register_pretty_printer(None, build_regex_match_pretty_printer(), replace=True)
ThreadDumpCmd()
TimerDumpCmd()
