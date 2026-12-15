# 添加源文件
add_library(Lib STATIC
    type/type_list.c
    type/type_hash.c
    type/type_atom_queue.c
    type/type_heap.c
    type/type_skiplist.c
    event/ev_thread.c
    mp/mp.c
    mp/mp_fixed.c
    mp/mp_nonfixed.c
    mp/mp_slab.c
    event/ev_lock.c
    msg_q/msg_q.c
    plat/debug.c
    thp/thp.c
    event/ev_timer.c
    event/ev_loop.c
    swdg/swdg.c
    ipc/uds/uds.c
    ipc/uss/uss.c
    ipc/shm/shm.c
    fifo/fifo.c
    json_util/json_util.c
    dbuf/dbuf.c
    filter/filter.c
    sort/sort.c
    fsm/fsm.c
)

# 保存临时文件
set_source_files_properties(thp/thp.c PROPERTIES COMPILE_FLAGS "-save-temps")

# 添加链接库
target_link_libraries(Lib
    atomic
    Mgnt
    Proc
)

# 添加头文件路径
target_include_directories(Lib PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)