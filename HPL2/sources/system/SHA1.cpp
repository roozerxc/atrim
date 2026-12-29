/*
 * SHA1.cpp
 *
 *  Copyright (C) 1998, 2009
 *  Paul E. Jones <paulej@packetizer.com>
 *  All Rights Reserved.
 *
 *  Intregration into HPL2 engine and using std string / wstring input and outputs
 *  Edward Rudd <urkle@outoforder.cc>
 *
 *  Description:
 *      This class implements the Secure Hashing Standard as defined
 *      in FIPS PUB 180-1 published April 17, 1995.
 *
 *      The Secure Hashing Standard, which uses the Secure Hashing
 *      Algorithm (SHA), produces a 160-bit message digest for a
 *      given data stream.  In theory, it is highly improbable that
 *      two messages will produce the same message digest.  Therefore,
 *      this algorithm can serve as a means of providing a "fingerprint"
 *      for a message.
 *
 *  Portability Issues:
 *      SHA-1 is defined in terms of 32-bit "words".  This code was
 *      written with the expectation that the processor has at least
 *      a 32-bit machine word size.  If the machine word size is larger,
 *      the code should still function properly.  One caveat to that
 *      is that the input functions taking characters and character arrays
 *      assume that only 8 bits of information are stored in each character.
 *
 *  Caveats:
 *      SHA-1 is designed to work with messages less than 2^64 bits long.
 *      Although SHA-1 allows a message digest to be generated for
 *      messages of any number of bits less than 2^64, this implementation
 *      only works with messages with a length that is a multiple of 8
 *      bits.
 *
 */

#include "system/SHA1.h"
#include "system/String.h"

#include <cstring>
#include <sstream>

namespace hpl
{

static inline unsigned RotateLeft(unsigned word, int bits)
{
    return (word << bits) | (word >> (32 - bits));
}

/*
 *  The word for step t (16-79). Only the last 16 words are needed, so they are kept in a ring.
 */
static inline unsigned NextWord(unsigned *W, int t)
{
    const unsigned word = RotateLeft(W[(t + 13) & 15] ^ W[(t + 8) & 15] ^ W[(t + 2) & 15] ^ W[t & 15], 1);
    W[t & 15] = word;
    return word;
}

/*
 *  SHA1
 *
 *  Description:
 *      This is the constructor for the sha1 class.
 *
 *  Parameters:
 *      None.
 *
 *  Returns:
 *      Nothing.
 *
 *  Comments:
 *
 */
SHA1::SHA1()
{
    Reset();
}

/*
 *  ~SHA1
 *
 *  Description:
 *      This is the destructor for the sha1 class
 *
 *  Parameters:
 *      None.
 *
 *  Returns:
 *      Nothing.
 *
 *  Comments:
 *
 */
SHA1::~SHA1()
{
    // The destructor does nothing
}

void SHA1::Reset()
{
    Length_Low          = 0;
    Length_High         = 0;
    Message_Block_Index = 0;

    H[0]        = 0x67452301;
    H[1]        = 0xEFCDAB89;
    H[2]        = 0x98BADCFE;
    H[3]        = 0x10325476;
    H[4]        = 0xC3D2E1F0;

    Computed    = false;
    Corrupted   = false;
}

SHA1 &SHA1::reset(SHA1& o)
{
    o.Reset();
    return o;
}

bool SHA1::Result(unsigned *message_digest_array)
{
    int i;                                  // Counter

    if (Corrupted)
    {
        return false;
    }

    if (!Computed)
    {
        PadMessage();
        Computed = true;
    }

    for(i = 0; i < 5; i++)
    {
        message_digest_array[i] = H[i];
    }

    return true;
}


bool SHA1::Result(tString &hex)
{
    if (Corrupted)
    {
        return false;
    }

    if (!Computed)
    {
        PadMessage();
        Computed = true;
    }

    /*std::ostringstream ss;
    ss.setf(std::ios::hex, std::ios::basefield);
    ss.setf(std::ios::uppercase);
    for (int i = 0; i < 5; i++) {
        ss << H[i];
    }
    hex.assign(ss.str());*/
    char buffer[64];
    hex = "";
    for (int i = 0; i < 5; i++)
    {
        snprintf(buffer, sizeof(buffer), "%08x", H[i]);
        hex += buffer;
    }

    return true;
}

SHA1 &SHA1::operator>>(tString &hex)
{
    Result(hex);

    return *this;
}

SHA1 &SHA1::operator>>(tWString &hex)
{
    tString t;
    Result(t);
    hex.assign(cString::To16Char(t));

    return *this;
}

void SHA1::Input(   const unsigned char *message_array,
                    unsigned            length)
{
    if (!length)
    {
        return;
    }

    if (Computed || Corrupted)
    {
        Corrupted = true;
        return;
    }

    // Message length in bits
    const unsigned old_length_low = Length_Low;
    const unsigned old_length_high = Length_High;
    Length_Low += length << 3;
    Length_High += (length >> 29) + (Length_Low < old_length_low ? 1 : 0);
    if (Length_High < old_length_high)
    {
        Corrupted = true;                       // Message is too long
        return;
    }

    // Fill up the block started by the last call
    if (Message_Block_Index > 0)
    {
        const unsigned space = 64 - (unsigned)Message_Block_Index;
        const unsigned part = length < space ? length : space;
        memcpy(Message_Block + Message_Block_Index, message_array, part);
        Message_Block_Index += (int)part;
        message_array += part;
        length -= part;

        if (Message_Block_Index < 64)
        {
            return;
        }
        ProcessMessageBlock(Message_Block);
        Message_Block_Index = 0;
    }

    // Whole blocks need no copy
    while (length >= 64)
    {
        ProcessMessageBlock(message_array);
        message_array += 64;
        length -= 64;
    }

    // Keep the rest for the next call
    if (length > 0)
    {
        memcpy(Message_Block, message_array, length);
        Message_Block_Index = (int)length;
    }
}

void SHA1::Input(const tString &message)
{
    Input((const unsigned char *)message.data(), (unsigned int)message.length());
}

void SHA1::Input(const tWString &message)
{
    Input(cString::To8Char(message));
}

SHA1 &SHA1::operator<<(tString message)
{
    Input(message);

    return *this;
}

SHA1 &SHA1::operator<<(tWString message)
{
    Input(message);

    return *this;
}

SHA1 &SHA1::operator <<(SHA1 & (*__mf)(SHA1 &))
{
    return __mf(*this);
}

/*
 *  One step. Instead of moving the five values along after each step, SHA1_STEPS gives
 *  them in a different order, after five steps they are back in place.
 */
#define SHA1_STEP(a, b, c, d, e, F, K, word) \
    e += RotateLeft(a, 5) + F(b, c, d) + K + (word); \
    b = RotateLeft(b, 30);

#define SHA1_STEPS(t, F, K) \
    SHA1_STEP(A, B, C, D, E, F, K, NextWord(W, t)) \
    SHA1_STEP(E, A, B, C, D, F, K, NextWord(W, t + 1)) \
    SHA1_STEP(D, E, A, B, C, F, K, NextWord(W, t + 2)) \
    SHA1_STEP(C, D, E, A, B, F, K, NextWord(W, t + 3)) \
    SHA1_STEP(B, C, D, E, A, F, K, NextWord(W, t + 4))

#define SHA1_CHOOSE(b, c, d) (d ^ (b & (c ^ d)))
#define SHA1_PARITY(b, c, d) (b ^ c ^ d)
#define SHA1_MAJORITY(b, c, d) ((b & c) | (d & (b | c)))

void SHA1::ProcessMessageBlock(const unsigned char *block)
{
    int         t;                          // Loop counter
    unsigned    W[16];                      // Last 16 words of the word sequence
    unsigned    A, B, C, D, E;              // Word buffers

    for(t = 0; t < 16; t++)
    {
        W[t] = ((unsigned) block[t * 4]) << 24;
        W[t] |= ((unsigned) block[t * 4 + 1]) << 16;
        W[t] |= ((unsigned) block[t * 4 + 2]) << 8;
        W[t] |= ((unsigned) block[t * 4 + 3]);
    }

    A = H[0];
    B = H[1];
    C = H[2];
    D = H[3];
    E = H[4];

    // The first 16 steps use the words of the block itself
    for(t = 0; t < 15; t += 5)
    {
        SHA1_STEP(A, B, C, D, E, SHA1_CHOOSE, 0x5A827999u, W[t])
        SHA1_STEP(E, A, B, C, D, SHA1_CHOOSE, 0x5A827999u, W[t + 1])
        SHA1_STEP(D, E, A, B, C, SHA1_CHOOSE, 0x5A827999u, W[t + 2])
        SHA1_STEP(C, D, E, A, B, SHA1_CHOOSE, 0x5A827999u, W[t + 3])
        SHA1_STEP(B, C, D, E, A, SHA1_CHOOSE, 0x5A827999u, W[t + 4])
    }
    SHA1_STEP(A, B, C, D, E, SHA1_CHOOSE, 0x5A827999u, W[15])
    SHA1_STEP(E, A, B, C, D, SHA1_CHOOSE, 0x5A827999u, NextWord(W, 16))
    SHA1_STEP(D, E, A, B, C, SHA1_CHOOSE, 0x5A827999u, NextWord(W, 17))
    SHA1_STEP(C, D, E, A, B, SHA1_CHOOSE, 0x5A827999u, NextWord(W, 18))
    SHA1_STEP(B, C, D, E, A, SHA1_CHOOSE, 0x5A827999u, NextWord(W, 19))

    for(t = 20; t < 40; t += 5)
    {
        SHA1_STEPS(t, SHA1_PARITY, 0x6ED9EBA1u)
    }
    for(t = 40; t < 60; t += 5)
    {
        SHA1_STEPS(t, SHA1_MAJORITY, 0x8F1BBCDCu)
    }
    for(t = 60; t < 80; t += 5)
    {
        SHA1_STEPS(t, SHA1_PARITY, 0xCA62C1D6u)
    }

    H[0] += A;
    H[1] += B;
    H[2] += C;
    H[3] += D;
    H[4] += E;
}

#undef SHA1_STEP
#undef SHA1_STEPS
#undef SHA1_CHOOSE
#undef SHA1_PARITY
#undef SHA1_MAJORITY

void SHA1::PadMessage()
{
    /*
     *  Check to see if the current message block is too small to hold
     *  the initial padding bits and length.  If so, we will pad the
     *  block, process it, and then continue padding into a second block.
     */
    if (Message_Block_Index > 55)
    {
        Message_Block[Message_Block_Index++] = 0x80;
        while(Message_Block_Index < 64)
        {
            Message_Block[Message_Block_Index++] = 0;
        }

        ProcessMessageBlock(Message_Block);
        Message_Block_Index = 0;

        while(Message_Block_Index < 56)
        {
            Message_Block[Message_Block_Index++] = 0;
        }
    }
    else
    {
        Message_Block[Message_Block_Index++] = 0x80;
        while(Message_Block_Index < 56)
        {
            Message_Block[Message_Block_Index++] = 0;
        }

    }

    /*
     *  Store the message length as the last 8 octets
     */
    Message_Block[56] = (Length_High >> 24) & 0xFF;
    Message_Block[57] = (Length_High >> 16) & 0xFF;
    Message_Block[58] = (Length_High >> 8) & 0xFF;
    Message_Block[59] = (Length_High) & 0xFF;
    Message_Block[60] = (Length_Low >> 24) & 0xFF;
    Message_Block[61] = (Length_Low >> 16) & 0xFF;
    Message_Block[62] = (Length_Low >> 8) & 0xFF;
    Message_Block[63] = (Length_Low) & 0xFF;

    ProcessMessageBlock(Message_Block);
    Message_Block_Index = 0;
}

}
