#include "cpu_common.h"

/* 每个阶段通过 CPU 结构体中的暂存值传递数据。请补全以下六个阶段。 */
void fetch(CPU *cpu)
{
    uint64_t byte0 = read_mem(cpu, cpu->pc, 1);
    if (cpu->stat != AOK) return;
    cpu->icode = (int)(byte0 >> 4);
    cpu->ifun = (int)(byte0 & 15);

    /* TODO: 校验指令和寄存器编码，处理 halt，读取寄存器字节和立即数，计算 valP。
       完成实现后删除下面的占位状态。 */
       //指令编码是否合法
       if(cpu->icode>I_POPQ){
        cpu->stat=INS;
        return;
       }
       //功能码合法
       int maxfun=0;
       switch(cpu->icode){
        case I_ALU:{
            maxfun=3;
            break;
        }
        case I_JMP:
        case I_RRMOVQ:{
            maxfun=6;
            break;
        }
       }
       if(cpu->ifun>maxfun){
        cpu->stat=INS;
        return;
       }
       //halt
       if(cpu->icode==I_HALT){
        cpu->stat=HLT;
        return;
       }
       //need reg/valC or not
       int need_reg=1;
       int need_C=0;
       switch(cpu->icode){
        case I_NOP:
        case I_RET:{
            need_reg=0;
            break;
        }
        case I_IRMOVQ:
        case I_RMMOVQ:
        case I_MRMOVQ:{
            need_C=1;
            break;
        }
        case I_JMP:
        case I_CALL:{
            need_reg=0;
            need_C=1;
            break;
        }
       }
       //读取
       cpu->rA=RNONE;
       cpu->rB=RNONE;
       uint64_t next=cpu->pc+1;

       if(need_reg==1){
        int need_rA=(cpu->icode!=I_IRMOVQ);
        int need_rB=(cpu->icode!=0xA&&cpu->icode!=0xB);
        uint64_t byte1=read_mem(cpu,next,1);
        if(cpu->stat!=AOK) return;
        //寄存器校验
        int r1=(int)byte1>>4;
        int r2=(int)byte1&15;

        if((need_rA&&r1==RNONE)||(!need_rA&&r1!=RNONE)||(need_rB&&r2==RNONE)||(!need_rB&&r2!=RNONE)){
            cpu->stat=INS;
            return;
        }
        //读reg
        cpu->rA=r1;
        cpu->rB=r2;
        next++;
       }

       if(need_C==1){
        cpu->valC=read_mem(cpu,next,8);
        if(cpu->stat!=AOK) return;
        next+=8;
       }

       //计算valP
       cpu->valP=next;
}

void decode(CPU *cpu)
{
    /* TODO: 根据指令选择源寄存器，将读取的值写入 valA 和 valB。
       栈操作隐式使用 RSP，RNONE 对应的值为 0。 */
    cpu->valA=0;
    cpu->valB=0;
    //按照需要读取的值分类
    switch(cpu->icode){
        case I_RMMOVQ:
        case I_ALU:{
            cpu->valA=cpu->reg[cpu->rA];
            cpu->valB=cpu->reg[cpu->rB];
            break;
        }
        case I_RRMOVQ:{
            cpu->valA=cpu->reg[cpu->rA];
            break;
        }
        case I_MRMOVQ:{
            cpu->valB=cpu->reg[cpu->rB];
            break;
        }
        case I_PUSHQ:{
            cpu->valA=cpu->reg[cpu->rA];
            cpu->valB=cpu->reg[RSP];
            break;
        }
        case I_POPQ:
        case I_RET:{
            cpu->valB=cpu->reg[RSP];
            cpu->valA=cpu->reg[RSP];
            break;
        }
        case I_CALL:{
            cpu->valB=cpu->reg[RSP];
            break;
        }
        default:{
            return;
        }
    }
    return;
}

void execute(CPU *cpu)
{
    /* TODO: 选择 ALU 操作数并计算 valE。OPq 更新 ZF、SF、OF。
       条件传送和跳转使用 check_cond 计算 cnd。使用无符号运算实现 64 位回绕。 */
    if(cpu->icode==I_NOP) return;
    if(cpu->icode==I_RRMOVQ){
            cpu->cnd=check_cond(cpu,cpu->ifun);
                cpu->valE=cpu->valA;
        }
    if(cpu->icode==I_IRMOVQ){
        cpu->valE=cpu->valC;
    }
    if(cpu->icode==I_RMMOVQ||cpu->icode==I_MRMOVQ){
        cpu->valE=cpu->valB+cpu->valC;
    }
    if(cpu->icode==I_ALU){
        switch(cpu->ifun){
            case 0:{
                cpu->valE=cpu->valA+cpu->valB;
                break;
            }
            case 1:{
                cpu->valE=cpu->valB-cpu->valA;
                break;
            }
            case 2:{
                cpu->valE=cpu->valA&cpu->valB;
                break;
            }
            case 3:{
                cpu->valE=cpu->valA^cpu->valB;
                break;
            }
        }
        //更新条件码
        cpu->zf=(cpu->valE==0);
        cpu->sf=(cpu->valE>>63);
        int signa=(int)(cpu->valA>>63);
        int signb=(int)(cpu->valB>>63);
        
        cpu->of=0;
        if(cpu->ifun==0){
            cpu->of=(signa==signb)&&(cpu->sf!=signb);
        }else if(cpu->ifun==1){
            cpu->of=(signa!=signb)&&(cpu->sf!=signb);
        }
    }
    if(cpu->icode==I_JMP){
        cpu->cnd=check_cond(cpu,cpu->ifun);
    }
    if(cpu->icode==I_CALL||cpu->icode==I_PUSHQ){
        cpu->valE=cpu->valB-8;
    }
    if(cpu->icode==I_RET||cpu->icode==I_POPQ){
        cpu->valE=cpu->valB+8;
    }
    return;
}

void memory_stage(CPU *cpu)
{
    /* TODO: 根据指令访问内存。pushq 写入 valA，call 写入 valP。
       读取操作将结果写入 valM，使用 read_mem 和 write_mem 检查地址。 */
    //写入内存
    switch(cpu->icode){
        case I_RMMOVQ:
        case I_PUSHQ:{
            write_mem(cpu,cpu->valE,8,cpu->valA);
            if(cpu->stat!=AOK) return;
            break;
    }
    case I_CALL:{
        write_mem(cpu,cpu->valE,8,cpu->valP);
        if(cpu->stat!=AOK) return;
        break;
    }
    //读出内存->valM
    case I_MRMOVQ:{
        cpu->valM=read_mem(cpu,cpu->valE,8);
        if(cpu->stat!=AOK) return;
        break;
    }
    case I_POPQ:
    case I_RET:{
        cpu->valM=read_mem(cpu,cpu->valA,8);
        if(cpu->stat!=AOK) return;
        break;
    }
    default:{
        break;
    }
  }
  return;
}

void write_back(CPU *cpu)
{
    /* TODO: 选择 dstE、dstM 并写入寄存器。
       若两者均为 RSP，valM 应覆盖 valE。 */
    switch(cpu->icode){
        //reg[rB]<-valE
        case I_RRMOVQ:{
            if(cpu->cnd){
                cpu->reg[cpu->rB]=cpu->valE;
            }
            break;
        }
        case I_IRMOVQ:
        case I_ALU:{
            cpu->reg[cpu->rB]=cpu->valE;
            break;
        }
        //reg[rA]<-valM
        case I_MRMOVQ:{
            cpu->reg[cpu->rA]=cpu->valM;
            break;
        }
        //reg[RSP]<-valE
        case I_PUSHQ:
        case I_CALL:
        case I_RET:{
            cpu->reg[RSP]=cpu->valE;
            break;
        }
        //reg[RSP]<-valE,reg[rA]<-valM
        case I_POPQ:{
            cpu->reg[RSP]=cpu->valE;
            cpu->reg[cpu->rA]=cpu->valM;
            break;
        }
        default:{
            break;
        }
    }
    return;
}

void update_pc(CPU *cpu)
{
    /* TODO: 按 call、条件跳转、ret 或顺序执行选择下一条指令的地址。 */
    switch(cpu->icode){
        //pc<-valC
        case I_CALL:{
            cpu->pc=cpu->valC;
            break;
        }
        //pc<-valC,cm
        case I_JMP:{
            if(cpu->cnd){
                cpu->pc=cpu->valC;
            }
            else{
                cpu->pc=cpu->valP;
            }
            break;
        }
        //pc<-valM
        case I_RET:{
            cpu->pc=cpu->valM;
            break;
        }
        //pc<-valP
        default:{
            cpu->pc=cpu->valP;
            break;
        }
    }
    return;
}
